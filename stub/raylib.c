#include "raylib.h"
static int ready,frames;
void InitWindow(int a,int b,const char*c){ready=1;}bool IsWindowReady(void){return ready;}bool WindowShouldClose(void){return frames>=600;}
void SetTargetFPS(int a){}void InitAudioDevice(void){}void BeginDrawing(void){}void EndDrawing(void){frames++;}void ClearBackground(Color c){}
float GetFrameTime(void){return 1.0f/60;}void DrawRectangleRec(Rectangle r,Color c){}void DrawCircleV(Vector2 v,float f,Color c){}
void DrawText(const char*s,int a,int b,int d,Color c){}Texture2D LoadTexture(const char*p){Texture2D t={1,64,64};return t;}void DrawTexture(Texture2D t,int a,int b,Color c){}
Sound LoadSound(const char*p){Sound s={0};return s;}void PlaySound(Sound s){}bool IsKeyDown(int k){return 0;}bool IsKeyPressed(int k){return 0;}
int GetMouseX(void){return 0;}int GetMouseY(void){return 0;}bool IsMouseButtonDown(int b){return 0;}
void DrawTexturePro(Texture2D t,Rectangle a,Rectangle b,Vector2 o,float r,Color c){}void BeginMode3D(Camera3D c){}void EndMode3D(void){}
void DrawCube(Vector3 p,float a,float b,float d,Color c){}void DrawSphere(Vector3 p,float r,Color c){}void DrawGrid(int n,float g){}
Model LoadModel(const char*p){Model m={1};return m;}void DrawModelEx(Model m,Vector3 p,Vector3 a,float g,Vector3 s,Color c){}
void DrawLineEx(Vector2 a,Vector2 b,float t,Color c){}int MeasureText(const char*s,int n){return 8;}void DrawLine3D(Vector3 a,Vector3 b,Color c){}void DrawCylinder(Vector3 p,float a,float b,float h,int n,Color c){}
Font LoadFontEx(const char*p,int s,int*c,int n){Font f={s};return f;}void DrawTextEx(Font f,const char*s,Vector2 p,float a,float b,Color c){}bool IsMouseButtonPressed(int b){return 0;}float GetMouseWheelMove(void){return 0;}
