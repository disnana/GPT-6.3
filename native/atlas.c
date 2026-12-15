#include "interior.h"
#include <math.h>

#define WATER 0x104663bc
#define TRIM 0x5496b8dd
#define CYAN 0x74fbffff
#define GOLD 0xffbf63ff
#define ICE 0xd4ecffff
#define INK 0x031426ff
#define CX 520.f

// One projection for geometry, markers, guidance and picking. Forward is up.
typedef struct { float k, cy; } Plan;
static Plan projection(const App *a) {
    if (a->walk.station)
        return (Plan){8.5f, 573};
    float k = 438 / (10 + deck_extension(a->p.model));
    return (Plan){k, 220 + 5*k};
}
static void room(Plan p, float x, float z, float w, float h) {
    float l = CX + (x-w/2)*p.k, t = p.cy - (z+h/2)*p.k;
    box(l,t,w*p.k,h*p.k,TRIM);
    box(l+1,t+1,w*p.k-2,h*p.k-2,0x0b2b43ff);
    box(l+4,t+4,w*p.k-8,h*p.k-8,WATER);
}
static void station(Plan p) {
    room(p,0,33.5f,27.2f,20);
    room(p,0,0,16,22);
    room(p,0,17,6.4f,16);
    for (int i = -1; i <= 1; i += 2) {
        float edge = CX+i*110;
        for (int j = 0; j < 6; ++j)
            line(CX+i*(8+j*16),209,CX+i*(20+j*16),209,3,CYAN);
        line(edge,218,edge,365,2,TRIM);
        for (int j = 0; j < 4; ++j) {
            float y = 224+j*36;
            line(edge-i*4,y,edge-i*4,y+24,6,0x78cce956);
        }
        line(CX+20*i,380,CX+20*i,486,2,TRIM);
        for (int j = 0; j < 11; ++j)
            line(CX+i*14,383+j*10,CX+i*25,383+j*10,2,TRIM);
        for (int j = 0; j < 2; ++j) {
            float y = 514+j*69;
            box(CX+i*50-7,y,14,48,0x0b2138ff);
            line(CX+i*43,y+7,CX+i*43,y+41,2,TRIM);
        }
        line(CX+i*10,660,CX+i*60,660,3,TRIM);
    }
    ring(CX,285,44,1,TRIM);
    ring(CX,285,37,1,TRIM);
    for (int i = 0; i < 4; ++i)
        box(CX-6,236+i*34,12,2,TRIM);
    line(506,662,534,662,4,CYAN);
}
static void ship_plan(Plan p) {
    float k = p.k, aft = p.cy+5*k;
    // Faint swept wings distinguish the exterior silhouette from accessible rooms.
    for (int s = -1; s <= 1; s += 2) {
        float root = CX+s*3*k, tip = CX+s*191;
        tri(root,240,tip,aft-10,root,aft+18,0x4797bf26);
        line(root,240,tip,aft-10,1,0x61acd47f);
        line(tip,aft-10,root,aft+18,1,0x61acd47f);
        float motor = root+s*22;
        box(motor-9,aft-48,18,77,0x164264cc);
        box(motor-7,aft+24,14,3,CYAN);
        for (int i = 0; i < 5; ++i)
            box(motor-5,aft-32+8*i,10,2,TRIM);
    }
    room(p,0,0,6.2f,10);
    float extra = (658-aft)/k;
    room(p,0,-5-extra*.5f,2.8f,extra);
    for (int s = -1; s <= 1; s += 2) {
        float x = CX+s*2.38f*k;
        box(x-9,p.cy-1.2f*k,18,2.4f*k,0x041f34ff);
        line(x-s*9,p.cy-k,x-s*9,p.cy+k,2,CYAN);
        box(x-8,aft-15,16,12,TRIM);
        line(CX+s*2.85f*k,225,CX+s*1.6f*k,225,3,CYAN);
        line(CX+s*1.6f*k,225,CX+s*.7f*k,212,2,CYAN);
        for (int j=0;j<3;j++)
            box(CX+s*1.6f*k-5,aft+9+j*15,10,11,TRIM);
        box(CX+s*k-7,220+1.75f*k,14,21,TRIM);
        line(CX+s*.7f*k,aft+5,CX+s*.7f*k,651,1,TRIM);
    }
    line(506,657,534,657,4,CYAN);
}
static bool in_area(bool port, int i) {
    return port ? i>=4 && i<=16 : (i>=0 && i<=3) || i==17 || i==18;
}
typedef struct { float x,y,left,top; } Pin;
static Pin locate(const App *a, Plan p, int id) {
    Vec v = deck_point(a,id);
    float x = CX+v.x*p.k, y = p.cy-v.z*p.k;
    return (Pin){x,y,v.x < 0 ? 216 : v.x > 0 ? 675 : 445,
                 v.x != 0 ? y-14 : v.z > 0 ? 171 : 676};
}
int atlas_hit(const App *a, float x, float y) {
    Plan p = projection(a);
    for (int i=0; i<19; i++) {
        if (!in_area(a->walk.station,i))
            continue;
        Pin b = locate(a,p,i);
        if (hypotf(x-b.x,y-b.y)<=15 ||
            (x>=b.left && x<b.left+150 && y>=b.top && y<b.top+28))
            return i;
    }
    return -1;
}
static void guide(float x, float y, float tx, float ty, float time) {
    float d = hypotf(tx-x,ty-y);
    if (d<1) return;
    float u = (tx-x)/d, v = (ty-y)/d;
    line(x,y,tx,ty,6,0x031426aa);
    for (float r = fmodf(time*26,14)-14; r<d; r+=14) {
        float start = fmaxf(0,r), end = fminf(d,r+9);
        if (end>start)
            line(x+u*start,y+v*start,x+u*end,y+v*end,3,GOLD);
    }
}
void atlas_draw(const App *a, int highlight) {
    Plan p = projection(a);
    bool port = a->walk.station;
    float x = CX+a->walk.x*p.k, y = p.cy-a->walk.z*p.k;
    if (port) station(p);
    else ship_plan(p);
    if (in_area(port,highlight)) {
        Pin b = locate(a,p,highlight);
        float z = deck_point(a,highlight).z;
        float upper = port ? 23.5f : -4.36f, lower = port ? 10.45f : -5.45f;
        if ((a->walk.z>lower && z<upper) || (a->walk.z<upper && z>lower)) {
            float start = p.cy-p.k*SDL_clamp(a->walk.z,lower,upper);
            float end = p.cy-p.k*SDL_clamp(z,lower,upper);
            guide(x,y,CX,start,a->time);
            guide(CX,start,CX,end,a->time);
            guide(CX,end,b.x,b.y,a->time);
        } else guide(x,y,b.x,b.y,a->time);
    }
    for (int i=0;i<19;i++) {
        if (!in_area(port,i)) continue;
        Pin b = locate(a,p,i);
        bool selected = i==highlight;
        Color ink = selected ? GOLD : TRIM;
        if (b.x!=CX)
            line(b.x,b.y,b.x<CX?b.left+150:b.left,b.y,1.5f,ink);
        box(b.left,b.top,150,28,selected?0x643f21ed:0x0d3149dd);
        box(b.left,b.top,3,28,ink);
        const char *name = deck_label(i);
        float size = 16, width = measure(size,name);
        if (width>136) size *= 136/width;
        text(b.left+75-measure(size,name)/2,b.top+4,size,selected?GOLD:ICE,name);
        disk(b.x,b.y,8,INK);
        ring(b.x,b.y,7,1.5f,ink);
        disk(b.x,b.y,3,selected?GOLD:ICE);
        if (selected)
            ring(b.x,b.y,12+2*sinf(4*a->time),1.5f,GOLD);
    }
    float u = sinf(a->walk.yaw), v = -cosf(a->walk.yaw);
    disk(x,y,12,INK);
    ring(x,y,12,1,CYAN);
    tri(x+17*u,y+17*v,x-6*u-6*v,y-6*v+6*u,x-6*u+6*v,y-6*v-6*u,CYAN);
}
