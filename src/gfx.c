/* ---------- graphics, input and sound on top of raylib ---------- */
#include <raylib.h>
static void ari_need(int l){if(!IsWindowReady())ari_fail("call window() first",l);}
static Color ari_color(const char*n,int l){static const struct{const char*n;Color c;}t[]={
 {"black",{0,0,0,255}},{"white",{255,255,255,255}},{"red",{230,41,55,255}},{"green",{0,228,48,255}},{"blue",{0,121,241,255}},
 {"yellow",{253,249,0,255}},{"orange",{255,161,0,255}},{"purple",{200,122,255,255}},{"pink",{255,109,194,255}},{"gray",{130,130,130,255}},{"brown",{127,106,79,255}}};
 if(n[0]=='#'){size_t len=strlen(n+1);char*e;unsigned long v=strtoul(n+1,&e,16);
  if((len!=6&&len!=8)||*e||strchr("+- ",n[1]))ari_fail("color must look like #rrggbb or #rrggbbaa",l);
  if(len==6)v=(v<<8)|255;return (Color){v>>24,(v>>16)&255,(v>>8)&255,v&255};}
 for(int i=0;i<11;i++)if(!strcmp(n,t[i].n))return t[i].c;ari_fail("unknown color",l);return t[0].c;}
static int ari_key(const char*n,int l){
 if(n[0]&&!n[1]){char c=n[0];if(c>='a'&&c<='z')return c-32;if(c>='0'&&c<='9')return c;}
 if(!strcmp(n,"space"))return 32;if(!strcmp(n,"escape"))return 256;if(!strcmp(n,"enter"))return 257;
 if(!strcmp(n,"right"))return 262;if(!strcmp(n,"left"))return 263;if(!strcmp(n,"down"))return 264;if(!strcmp(n,"up"))return 265;
 ari_fail("unknown key",l);return 0;}
static void ari_window(long long w,long long h,const char*title,int l){if(w<1||h<1||w>16384||h>16384)ari_fail("bad window size",l);
 InitWindow((int)w,(int)h,title);if(!IsWindowReady())ari_fail("could not open a window",l);InitAudioDevice();SetTargetFPS(60);}
static _Bool ari_running(int l){ari_need(l);return !WindowShouldClose();}
static void ari_begin_frame(const char*c,int l){ari_need(l);BeginDrawing();ClearBackground(ari_color(c,l));}
static void ari_end_frame(int l){ari_need(l);EndDrawing();}
static double ari_frame_time(int l){ari_need(l);return GetFrameTime();}
static void ari_rect(double x,double y,double w,double h,const char*c,int l){ari_need(l);DrawRectangleRec((Rectangle){x,y,w,h},ari_color(c,l));}
static void ari_circle(double x,double y,double r,const char*c,int l){ari_need(l);DrawCircleV((Vector2){x,y},r,ari_color(c,l));}
static void ari_text(const char*s,double x,double y,long long size,const char*c,int l){ari_need(l);DrawText(s,(int)x,(int)y,(int)size,ari_color(c,l));}
/* images and sounds are loaded once, then reused */
static int ari_asset(char**names,int*n,const char*path,int l){for(int i=0;i<*n;i++)if(!strcmp(names[i],path))return i;
 if(*n>=128)ari_fail("too many images or sounds",l);if(!ari_exists(path))ari_fail("file not found",l);
 names[*n]=strcpy(malloc(strlen(path)+1),path);return -1-(*n)++;}
static void ari_image(const char*p,double x,double y,int l){static char*names[128];static Texture2D t[128];static int n;ari_need(l);
 int i=ari_asset(names,&n,p,l);if(i<0){i=-1-i;t[i]=LoadTexture(p);if(!t[i].id)ari_fail("could not load image",l);}
 DrawTexture(t[i],(int)x,(int)y,(Color){255,255,255,255});}
static void ari_play_sound(const char*p,int l){static char*names[128];static Sound s[128];static int n;ari_need(l);
 int i=ari_asset(names,&n,p,l);if(i<0){i=-1-i;s[i]=LoadSound(p);}PlaySound(s[i]);}
static _Bool ari_key_down(const char*k,int l){ari_need(l);return IsKeyDown(ari_key(k,l));}
static _Bool ari_key_pressed(const char*k,int l){ari_need(l);return IsKeyPressed(ari_key(k,l));}
static long long ari_mouse_x(int l){ari_need(l);return GetMouseX();}
static long long ari_mouse_y(int l){ari_need(l);return GetMouseY();}
static _Bool ari_mouse_down(int l){ari_need(l);return IsMouseButtonDown(0);}
/* x,y is the centre; frame counts from 0, left to right then top to bottom; angle is in degrees */
static void ari_sprite(const char*p,long long frame,long long fw,long long fh,double x,double y,double angle,double scale,int l){
 static char*names[128];static Texture2D t[128];static int n;ari_need(l);
 int i=ari_asset(names,&n,p,l);if(i<0){i=-1-i;t[i]=LoadTexture(p);if(!t[i].id)ari_fail("could not load image",l);}
 if(fw<1||fh<1||fw>t[i].width||fh>t[i].height||frame<0)ari_fail("bad sprite frame",l);
 long long cols=t[i].width/fw,f=frame%(cols*(t[i].height/fh));
 Rectangle src={(f%cols)*fw,(f/cols)*fh,fw,fh},dst={x,y,fw*scale,fh*scale};
 DrawTexturePro(t[i],src,dst,(Vector2){fw*scale/2,fh*scale/2},angle,(Color){255,255,255,255});}
static void ari_begin_3d(double cx,double cy,double cz,double tx,double ty,double tz,int l){ari_need(l);
 Camera3D c={{cx,cy,cz},{tx,ty,tz},{0,1,0},60,0};BeginMode3D(c);}
static void ari_end_3d(int l){ari_need(l);EndMode3D();}
static void ari_cube(double x,double y,double z,double w,double h,double d,const char*c,int l){ari_need(l);DrawCube((Vector3){x,y,z},w,h,d,ari_color(c,l));}
static void ari_sphere(double x,double y,double z,double r,const char*c,int l){ari_need(l);DrawSphere((Vector3){x,y,z},r,ari_color(c,l));}
static void ari_grid(long long n,double gap,int l){ari_need(l);DrawGrid((int)n,gap);}
static void ari_line(double a,double b,double c,double d,const char*col,int l){ari_need(l);DrawLineEx((Vector2){a,b},(Vector2){c,d},2,ari_color(col,l));}
static long long ari_text_width(const char*s,long long size,int l){ari_need(l);return MeasureText(s,(int)size);}
static void ari_line3d(double a,double b,double c,double x,double y,double z,const char*col,int l){ari_need(l);DrawLine3D((Vector3){a,b,c},(Vector3){x,y,z},ari_color(col,l));}
/* x,y,z is the base; a top radius of 0 makes a cone */
static void ari_cylinder(double x,double y,double z,double top,double bottom,double h,const char*c,int l){ari_need(l);DrawCylinder((Vector3){x,y,z},top,bottom,h,16,ari_color(c,l));}
static void ari_model(const char*p,double x,double y,double z,double scale,double angle,int l){static char*names[128];static Model m[128];static int n;ari_need(l);
 int i=ari_asset(names,&n,p,l);if(i<0){i=-1-i;m[i]=LoadModel(p);if(!m[i].meshCount)ari_fail("could not load model",l);}
 DrawModelEx(m[i],(Vector3){x,y,z},(Vector3){0,1,0},angle,(Vector3){scale,scale,scale},(Color){255,255,255,255});}
static _Bool ari_mouse_right(int l){ari_need(l);return IsMouseButtonDown(1);}
static _Bool ari_mouse_clicked(int l){ari_need(l);return IsMouseButtonPressed(0);}
static double ari_mouse_wheel(int l){ari_need(l);return GetMouseWheelMove();}
static void ari_text_font(const char*p,const char*s,double x,double y,long long size,const char*c,int l){static char*names[128];static Font f[128];static int n;ari_need(l);
 int i=ari_asset(names,&n,p,l);if(i<0){i=-1-i;f[i]=LoadFontEx(p,64,0,0);}DrawTextEx(f[i],s,(Vector2){x,y},size,1,ari_color(c,l));}
