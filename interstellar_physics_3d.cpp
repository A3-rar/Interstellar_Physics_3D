#include<raylib.h>
#include "camera3d_move.h"
#include<vector>
#include<rlgl.h>

bool followsun = false;
bool trails = true;
bool networks = false;
bool pause = false;
bool vsync = true;
bool antialiasing = true;
bool grid = true;

int FPS = 144;
int screenwidth = 1920;
int screenheight = 1080;
double accumulator = 0.0;
float trailfrequency = 25.0f; // Adjust this value to change the trail frequency, inversally affected
constexpr double GC = 6.67430e-11; // m^3 / (kg * s^2)
constexpr double AU_METERS = 1.495978707e11; //Astronomical unit
constexpr double PIXELS_PER_AU = 1000;  // Adjust this value to change the simulation scale
constexpr double AU_PER_PIXEL = 1.0 / PIXELS_PER_AU; 
constexpr double METERS_PER_PIXEL = AU_METERS * AU_PER_PIXEL;
static unsigned int TIME_SCALE = 60*60*24*30; // N simulated seconds per real second, current month/second
static double FIXED_DT; // Simulated seconds advanced per physics update, sqrt of timescale


class Planet {
public:
static constexpr int trailsize = 10000; //length of the trail
int front = -1;
int rear = -1;
float radius;
double mass;
float distance = 0.0f;
float distanceSquared=0.0f;
double distanceMeters=0;
double accelerationMeters=0;
double accelerationPixels=0;
double deltaVelocityPixels=0;
const std::vector<Planet>& planets;
Vector3 trailqueue[trailsize];
Vector3 position;
Vector3 velocity;
Vector3 direction = {0,0};
Vector3 dirnorm = {0,0};
Vector3 offset;
Color color;

Planet(double mas,float rad,Vector3 pos,Vector3 vel,Color clr,const std::vector<Planet>& plts):radius(rad),mass(mas),position(pos),velocity(vel),planets(plts),color(clr){}

void enqueue(Vector3 pos) {
    if (front == -1) {
        front = 0;
        rear = 0;
    } else {
        rear = (rear + 1) % trailsize;
        if (rear == front) {
            front = (front + 1) % trailsize;
        }
    }
    trailqueue[rear] = pos;
}

int physics(double delta){
    for(const Planet& other: planets){
        if(&other != this){
            offset = Vector3Subtract(other.position, position);
            distanceSquared = Vector3LengthSqr(offset);
            if (distanceSquared < 0.001f) {continue;}
            distance = sqrtf(distanceSquared);
            direction = Vector3Scale(offset, 1.0f / distance);
            dirnorm = Vector3Normalize(direction);
            distanceMeters = distance * METERS_PER_PIXEL;
            deltaVelocityPixels = (GC*other.mass/(distanceMeters*distanceMeters)) / METERS_PER_PIXEL * delta;
            velocity = Vector3Add(velocity,Vector3Scale(dirnorm, static_cast<float>(deltaVelocityPixels)));
        }
    }
    return 0;
}
int updateposition(double delta){
    position =  Vector3Add(position,Vector3Scale(velocity, static_cast<float>(delta)));

    if (rear == -1 || Vector3Distance(position, trailqueue[rear]) >= trailfrequency){
        enqueue(position);
    }
    return 0;
}

int trail(){
    int i = front;
    int mod;
    while (i!=rear){
        mod=(i+1)%trailsize;
        DrawLine3D(trailqueue[i],trailqueue[mod],color);
        i=mod;
    }
    
    return 0;
}

int network(){
    for(const Planet& other:planets){
        if(&other == this){continue;}
        DrawLine3D(this->position,other.position,GRAY);
    }
    return 0;
}
int render(){
    if(trails){
        trail();
    }
    if(networks){
        network();
    }
    DrawSphere(position,radius,color);
    return 0;
}
};

int actions(std::vector<Planet>& planets,Camera3D& cam){
    if(IsKeyPressed(KEY_F)){
        followsun =!followsun;
    }
    if(IsKeyPressed(KEY_R)){
        cam.position = { 0.0f, 1000, -1000.0f };
    }
    if(IsKeyPressed(KEY_T)){
        trails = !trails;
    }
    if(IsKeyPressed(KEY_N)){
        networks = !networks;
    }
    if(IsKeyPressed(KEY_P)){
        pause = !pause;
    }
    if(IsKeyPressed(KEY_X)){
        for(auto& plt:planets){
            plt.front = -1;
            plt.rear = -1;
        }
    }
    if(IsKeyPressed(KEY_G)){
        grid = !grid;
    }
    if(IsKeyPressed(KEY_M)){
        ToggleFullscreen();
    }
    if(trailfrequency <=1000 && trailfrequency >= 0){
        if(IsKeyPressed(KEY_LEFT_BRACKET)){
            trailfrequency += 50.0f;
        }
        if(IsKeyPressed(KEY_RIGHT_BRACKET)){
            trailfrequency -= 50.0f;
        }
    }else if(trailfrequency < 0){
        trailfrequency = 0;
    }else if(trailfrequency > 1000){
        trailfrequency = 1000;
    }

    if(TIME_SCALE <= 1866240000){
        if(TIME_SCALE >= 60 ){
            if(IsKeyPressed(KEY_UP)){
                TIME_SCALE *= 2;
            }
            if(IsKeyPressed(KEY_DOWN)){
                TIME_SCALE /= 2;
            }
        }
        else{
            TIME_SCALE = 60;
        }
    }
    else{
        TIME_SCALE = 1866240000;
    }
    return 0;
}

int loop(){
    rlSetClipPlanes(10,1000000); // Set clip planes distances for 3D rendering
    float delta;
    Camera3D cam = { 0 };
    cam.position = { 0.0f, 1000, -1000.0f };
    cam.target = { 0.0f, 0.0f, 0.0f };
    cam.up = { 0.0f, 1.0f, 0.0f };
    cam.fovy = 60.0f;
    cam.projection = CAMERA_PERSPECTIVE;
    DisableCursor();
    
    std::vector<Planet> planets = {
    // Sun (center)
    Planet(1.98847e30, 35*2, {0.0f, 0.0f, 0.0f}, {0.0f, 1000/METERS_PER_PIXEL, 0.0f}, YELLOW, planets),
    // Mercury (0.387098 AU): XZ orbital plane, tangential +Z velocity
    Planet(3.3011e23, 4*2, {static_cast<float>(0.387098 * PIXELS_PER_AU), 0.0f, 0.0f}, {0.0f, 0.0f, static_cast<float>(47360.0 / METERS_PER_PIXEL)}, GRAY, planets),
    // Venus (0.723332 AU)
    Planet(4.8675e24, 7*2, {static_cast<float>(0.723332 * PIXELS_PER_AU), 0.0f, 0.0f}, {0.0f, 0.0f, static_cast<float>(35020.0 / METERS_PER_PIXEL)}, ORANGE, planets),
    // Earth (1.000000 AU)
    Planet(5.9722e24, 8*2, {static_cast<float>(PIXELS_PER_AU), 0.0f, 0.0f}, {0.0f, 0.0f, static_cast<float>(29780.0 / METERS_PER_PIXEL)}, GREEN, planets),
    // Moon (384,400 km from Earth, moving relative to Earth)
    Planet(7.342e22, 2*2, {static_cast<float>(PIXELS_PER_AU + 384400000.0 / METERS_PER_PIXEL), 0.0f, 0.0f}, {0.0f, 0.0f, static_cast<float>((29780.0 + 1022.0) / METERS_PER_PIXEL)}, GRAY, planets),
    // Mars (1.523679 AU)
    Planet(6.4171e23, 5*2, {static_cast<float>(1.523679 * PIXELS_PER_AU), 0.0f, 0.0f}, {0.0f, 0.0f, static_cast<float>(24070.0 / METERS_PER_PIXEL)}, RED, planets),
    // Jupiter (5.2044 AU)
    Planet(1.8982e27, 22*2, {static_cast<float>(5.2044 * PIXELS_PER_AU), 0.0f, 0.0f}, {0.0f, 0.0f, static_cast<float>(13070.0 / METERS_PER_PIXEL)}, BEIGE, planets),
    // Saturn (9.5826 AU)
    Planet(5.6834e26, 18*2, {static_cast<float>(9.5826 * PIXELS_PER_AU), 0.0f, 0.0f}, {0.0f, 0.0f, static_cast<float>(9680.0 / METERS_PER_PIXEL)}, GOLD, planets),
    // Uranus (19.2184 AU)
    Planet(8.6810e25, 12*2, {static_cast<float>(19.2184 * PIXELS_PER_AU), 0.0f, 0.0f}, {0.0f, 0.0f, static_cast<float>(6800.0 / METERS_PER_PIXEL)}, SKYBLUE, planets),
    // Neptune (30.11 AU)
    Planet(1.0241e26, 11*2, {static_cast<float>(30.11 * PIXELS_PER_AU), 0.0f, 0.0f}, {0.0f, 0.0f, static_cast<float>(5430.0 / METERS_PER_PIXEL)}, BLUE, planets),
    // blackhole (50 AU)
    Planet(3*1.98847e30, 35*2, {static_cast<float>(50 * PIXELS_PER_AU), 0.0f, 0.0f}, {0.0f, 0.0f, 0.0f}, RAYWHITE, planets)
    };

//game loop
    while (!WindowShouldClose())
    {
        //logic
        delta = GetFrameTime();
        actions(planets,cam);
        MoveCamera(cam);
        UpdateCamera(&cam,CAMERA_FIRST_PERSON);
        if(followsun){
            //cam.position.x = planets[0].position.x;
            //cam.position.y = planets[0].position.y;
            cam.position.z = planets[0].position.z;
        }
        //physics
        FIXED_DT= sqrt(TIME_SCALE);
        if(!pause){
            accumulator += delta * TIME_SCALE;
        }
        while (accumulator >= FIXED_DT){
            for (Planet& pt : planets){
                pt.physics(FIXED_DT);
            }
            for (Planet& pt : planets){
                pt.updateposition(FIXED_DT);
            }
            accumulator -= FIXED_DT;
        }
        //canvas
        BeginDrawing();
        ClearBackground(BLACK);
        
        //camera
        BeginMode3D(cam);  
        if(grid){
            DrawGrid(10e2,PIXELS_PER_AU*10);
        }
        for (Planet& pt : planets){
            pt.render();
        }  
        EndMode3D();
        
        //hud
        DrawText("-Move camera with mouse\n-Wasd for horizontal movement\n QE for vertical movement\n-Press T to toggle trails\n-Press N to toggle networks\n-Press R to reset camera\n-Press F to follow sun\n-Press P to pause\n-Press UP or DOWN to change \nspeed\n-Press X to reset trails\n-Press M to toggle screenmode\n-Press [/] to decrease/\nincrease trail frequency\n-Press G to toggle grid\n", screenwidth-320, 15, 20, WHITE);
        DrawFPS(15,15);
        DrawText(TextFormat("Frame Time: %f", delta), 15, 35, 20, WHITE);
        DrawText(TextFormat("Speed(Months/sec): %d",TIME_SCALE/(60*60*24*30)), 15, 55, 20, WHITE);

        EndDrawing();

    }
    return 0;
}

int main(){
    
    // Initialize the window
    if(vsync){
        SetConfigFlags(FLAG_VSYNC_HINT);
    }
    if(antialiasing){
        SetConfigFlags(FLAG_MSAA_4X_HINT);
    }
    SetConfigFlags(FLAG_FULLSCREEN_MODE);
    SetTargetFPS(FPS);

    InitWindow(screenwidth,screenheight, "Space Physics System");
    screenwidth = GetMonitorWidth(GetCurrentMonitor());
    screenheight = GetMonitorHeight(GetCurrentMonitor());
    SetWindowSize(screenwidth,screenheight);

    loop();

    // Close the window and clean up
    CloseWindow();

    return 0;
}