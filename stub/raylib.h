#include <stdbool.h>
typedef struct{unsigned char r,g,b,a;}Color;typedef struct{float x,y;}Vector2;typedef struct{float x,y,width,height;}Rectangle;
typedef struct{unsigned int id;int width,height,mipmaps,format;}Texture2D;typedef struct{int x;}Sound;
typedef struct{float x,y,z;}Vector3;typedef struct{Vector3 position,target,up;float fovy;int projection;}Camera3D;
void DrawTexturePro(Texture2D,Rectangle,Rectangle,Vector2,float,Color);void BeginMode3D(Camera3D);void EndMode3D(void);
typedef struct{int meshCount;}Model;Model LoadModel(const char*);void DrawModelEx(Model,Vector3,Vector3,float,Vector3,Color);
void DrawLineEx(Vector2,Vector2,float,Color);int MeasureText(const char*,int);void DrawLine3D(Vector3,Vector3,Color);void DrawCylinder(Vector3,float,float,float,int,Color);
typedef struct{int baseSize;}Font;Font LoadFontEx(const char*,int,int*,int);void DrawTextEx(Font,const char*,Vector2,float,float,Color);
bool IsMouseButtonPressed(int);float GetMouseWheelMove(void);
void DrawCube(Vector3,float,float,float,Color);void DrawSphere(Vector3,float,Color);void DrawGrid(int,float);
void InitWindow(int,int,const char*);bool IsWindowReady(void);bool WindowShouldClose(void);void SetTargetFPS(int);void InitAudioDevice(void);
void BeginDrawing(void);void EndDrawing(void);void ClearBackground(Color);float GetFrameTime(void);
void DrawRectangleRec(Rectangle,Color);void DrawCircleV(Vector2,float,Color);void DrawText(const char*,int,int,int,Color);
Texture2D LoadTexture(const char*);void DrawTexture(Texture2D,int,int,Color);Sound LoadSound(const char*);void PlaySound(Sound);
bool IsKeyDown(int);bool IsKeyPressed(int);int GetMouseX(void);int GetMouseY(void);bool IsMouseButtonDown(int);
