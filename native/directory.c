#include "interior.h"
#include <math.h>
#include <stdio.h>
#define L(j,e) (english ? (e) : (j))
#define CYAN 0x77faffff
#define GOLD 0xffbf69ff
#define INK 0x031222ee
#define ICE 0xe3f8ffff
#define DIM 0x9cbcd5ff
static const int ship_ids[] = {0,1,2,17,18,3};
static const int port[] = {4,5,6,7,8,15,16,12,13,9,10,14,11};
static int count(const App *a) { return a->walk.station ? SDL_arraysize(port) : SDL_arraysize(ship_ids); }
static int marker(const App *a, int row) { return (a->walk.station ? port : ship_ids)[row]; }
static int row_of(const App *a, int id) {
    for (int i=0; i<count(a); i++)
        if (marker(a,i)==id) return i;
    return -1;
}

int deck_target(const App *a) {
    int pin = a->deck_pin[a->walk.station]-1;
    if (row_of(a,pin)>=0) return pin;
    if (!a->walk.station) return -1;
    if (a->p.parcel_to == port_id(a)+1) return 12;
    return survey_target(a);
}

// Route through the centre of each threshold, never across open space.
float deck_distance(const App *a,int id) {
    Vec t=deck_point(a,id);
    float x=a->walk.x,z=a->walk.z,d=0;
    float gate[]={10.5f,23.5f};
    for (int i=0; i<(a->walk.station?2:1); i++) {
        float g=a->walk.station ? gate[z<t.z ? i : 1-i] : -5;
        if ((g-z)*(g-t.z)<0) {
            d+=hypotf(x,g-z);
            z=g;
            x=0;
        }
    }
    return d+hypotf(x-t.x,z-t.z);
}
bool deck_near(const App *a, int id) {
    return row_of(a,id)>=0 && deck_distance(a,id)<=2.2f;
}

void directory_hint(const App *a) {
    if (!a->walk.station || a->crew.orders || (a->walk.z>7.21f && hypotf(a->walk.x+7.15f,a->walk.z-9.12f)<2.87f))
        return;
    char s[160];
    int p=port_id(a), id=survey_target(a);
    box(46,130,368,85,INK);
    box(46,130,3,85,GOLD);
    snprintf(s,sizeof s,"%s    /    %s     %d / 4",L("調査","Survey"),survey_title(a),a->p.survey[p]);
    text(64,141,18,GOLD,s);
    if (id>=0)
        snprintf(s,sizeof s,L("R  記録を調べる   /   %s","R  Scan   /   %s"),deck_label(id));
    else
        snprintf(s,sizeof s,"%s",L("調査完了    R  現地で再生","Complete    R  Replay at site"));
    text(64,177,17,id>=0 && deck_near(a,id)?CYAN:ICE,s);
    if (a->p.parcel_to) {
        const char *names[]={L("メリディアン","Meridian"),L("リング","Ring"),L("アンブラ","Umbra")};
        snprintf(s,sizeof s,L("配送先   %s   /   港運局","Parcel   /   %s courier"),names[a->p.parcel_to-1]);
        box(46,222,368,40,INK);
        text(64,230,17,CYAN,s);
    }
}

void directory_open(App *a) {
    console_drop(a);
    a->console.layout=a->console.latched=false;
    a->port_ui=DECK_ATLAS;
    int row=row_of(a,deck_target(a));
    a->port_row=row<0 ? 0 : row;
    audio_event(SOUND_DEPLOY);
}
void directory_key(App *a,SDL_Keycode key) {
    int n=count(a);
    if (key==SDLK_UP || key==SDLK_DOWN) {
        a->port_row=(a->port_row+n+(key==SDLK_UP?-1:1))%n;
        return;
    }
    if (key==SDLK_p) {
        a->p.deck_left^=1;
        a->p.deck_hidden=0;
        port_save(a);
        audio_event(SOUND_ROCKER);
        return;
    }
    if (key==SDLK_i) {
        a->p.deck_hidden^=1;
        port_save(a);
        audio_event(SOUND_ROCKER);
        return;
    }
    if (key==SDLK_RETURN || key==SDLK_KP_ENTER) {
        a->deck_pin[a->walk.station]=1+marker(a,a->port_row);
        if (a->p.deck_hidden) {
            a->p.deck_hidden=0;
            port_save(a);
        }
    } else if (key==SDLK_DELETE)
        a->deck_pin[a->walk.station]=0;
    else if (key!=SDLK_ESCAPE && key!=SDLK_TAB)
        return;
    a->port_ui=0;
    audio_event(SOUND_RETRACT);
}
void directory_click(App *a,float x,float y) {
    if (y>=729 && y<793) {
        if (x>=202 && x<500) directory_key(a,SDLK_i);
        else if (x>=510 && x<852) directory_key(a,SDLK_DELETE);
        else if (x>=874 && x<1398) directory_key(a,SDLK_RETURN);
        return;
    }
    if (x>=875 && x<1200 && y>=95 && y<150) {
        directory_key(a, SDLK_p);
        return;
    }
    if (x>1240 && x<1400 && y>=95 && y<150) {
        directory_key(a,SDLK_ESCAPE);
        return;
    }
    int row=x>=874 && x<1398 && y>=177 && y<177+40*count(a)
        ? (int)((y-177)/40) : row_of(a,atlas_hit(a,x,y));
    if (row>=0) {
        a->port_row=row;
        directory_key(a,SDLK_RETURN);
    }
}
static void button(int x,int width,const char *s,bool fill) {
    box(x,729,width,64,fill?CYAN:0x123451ff);
    text(x+(width-measure(20,s))/2,747,20,fill?INK:ICE,s);
}
void directory_draw(const App *a) {
    const bool station=a->walk.station;
    int focus=marker(a,a->port_row);
    box(0,0,1600,900,0x0006148c);
    box(172,76,1256,748,0x021325f5);
    box(172,76,1256,3,CYAN);
    box(172,76,5,80,CYAN);
    text(206,99,30,ICE,station?L("ステーション案内","Station directory"):L("船内案内","Ship directory"));
    text(550,108,17,CYAN,station?"PORT    /    WAYFINDING":"SHIP    /    WAYFINDING");
    box(875,95,325,48,0x123451ff);
    text(894,107,18,CYAN,a->p.deck_left ? L("P    表示位置   /   左下","P    Anchor   /   Lower left")
                                       : L("P    表示位置   /   右上","P    Anchor   /   Upper right"));
    text(1252,107,18,DIM,L("ESC   閉じる","ESC   Close"));
    box(202,153,1196,1,0x71ece884);
    box(202,169,638,540,0x072339c8);
    for(int x=218;x<840;x+=32) box(x,170,1,538,0x67bce61a);
    for(int y=186;y<708;y+=32) box(202,y,638,1,0x67bce61a);
    atlas_draw(a,focus);
    for(int i=0;i<count(a);++i) {
        int id=marker(a,i), y=177+40*i;
        bool selected=i==a->port_row;
        Color ink=selected?GOLD:ICE;
        box(874,y,524,38,selected?0x543e2cff:0x0c263df0);
        if(selected) box(874,y,4,38,GOLD);
        char s[64];
        snprintf(s,sizeof s,"%02d",i+1);
        text(891,y+8,16,DIM,s);
        text(944,y+6,19,ink,deck_label(id));
        if (station && id==survey_target(a)) text(1136,y+8,16,GOLD,L("調査","Scan"));
        if (station && id==12 && a->p.parcel_to==port_id(a)+1) text(1202,y+8,16,CYAN,L("納品","Claim"));
        snprintf(s,sizeof s,"%.1f m",deck_distance(a,id));
        text(1378-measure(17,s),y+8,17,ink,s);
    }
    if (!station) {
        text(894,472,18,CYAN,L("機内システム","Ship systems"));
        const char *desc[]={
            L("E  着席して操縦","E  Take the helm"), L("E  配電・機体の改装","E  Power / refits"),
            L("E  航路を設定","E  Set course"), L("E  気圧調整・開閉","E  Cycle the airlock"),
            L("E  食事を用意","E  Prepare a meal"), L("E  星合わせで遊ぶ","E  Play star alignment")};
        text(894,515,22,ICE,desc[a->port_row]);
        text(894,640,17,DIM,L("↑ ↓  選択    /    地図上でも指定できます","Up / Down to browse or click a marker"));
    }
    button(202,298,a->p.deck_hidden?L("I   地図を表示","I   Show map"):L("I   地図を隠す","I   Hide map"),false);
    button(510,342,L("DEL   自動案内に戻す","DEL   Auto guidance"),false);
    button(874,524,L("ENTER   目的地に設定","ENTER   Set waypoint"),true);
}

int directory_test(void) {
    App a={.preview=true,.walk={.active=true,.docked=true}};
    for(int i=0;i<2;i++) {
        a.walk.station=i;
        for(int j=0;j<count(&a);j++) {
            directory_open(&a);
            directory_click(&a,1000,194+j*40);
            if(a.port_ui || deck_target(&a)!=marker(&a,j)) return 1;
        }
        directory_open(&a);
        directory_key(&a,SDLK_i);
        if (!a.p.deck_hidden) return 1;
        directory_key(&a,SDLK_i);
        directory_key(&a,SDLK_DELETE);
        if (a.port_ui || a.deck_pin[i]) return 1;
    }
    return 0;
}
