/* Actual S60 backend and consumers; controlled physical SDL state/player. */
#include <SDL/SDL.h>
#include <assert.h>
#include <stdio.h>
#include <string.h>
#include "cpymo/cpymo_engine.h"
#include "cpymo/cpymo_config_ui.h"
#include "cpymo/cpymo_list_ui.h"
#include "cpymo/cpymo_save_global.h"
#include "cpymo/cpymo_movie.h"
#include "cpymo-backends/sdl1/cpymo_s60_app.h"
extern cpymo_engine engine;
extern SDL_Surface *framebuffer;
extern error_t cpymo_backend_font_init(const char *);
extern void cpymo_backend_font_free(void);
static Uint8 keys[SDLK_LAST];
static bool movie_finished;
static int movie_starts, confirmed;
int __wrap_cpymo_s60_movie_start(const char *path)
{ assert(strstr(path,"/video/probe.mp4")); ++movie_starts; return 0; }
int __wrap_cpymo_s60_movie_result(int *status)
{ if (!movie_finished) return 0; *status=0; return 1; }
Uint8 *__wrap_SDL_GetKeyState(int *count)
{ if(count)*count=SDLK_LAST; return keys; }
static bool event(SDLKey k,bool down)
{ keys[k]=down; return cpymo_s60_input_key_event(k,down); }
static void tap(SDLKey k) { event(k,true); event(k,false); }
static void sample(void)
{ engine.prev_input=engine.input; engine.input=cpymo_input_snapshot(); }
static void baseline(void)
{
    for(int k=0;k<SDLK_LAST;++k)event((SDLKey)k,false);
    cpymo_s60_input_focus(true);
    engine.input=engine.prev_input=cpymo_input_snapshot();
}
static void step(float dt)
{ bool redraw=false; assert(cpymo_engine_update(&engine,dt,&redraw)==CPYMO_ERR_SUCC); }
static size_t selection(void)
{ return cpymo_list_ui_encode_uint_node_dec(cpymo_list_ui_get_current_selected_const(&engine)); }
static void expect_tap(SDLKey k,size_t expected)
{ tap(k);step(.016f);assert(selection()==expected);step(.016f);assert(selection()==expected); }
static void post(SDLKey k,bool down)
{
    SDL_Event e;memset(&e,0,sizeof(e));e.key.type=down?SDL_KEYDOWN:SDL_KEYUP;
    e.key.state=down?SDL_PRESSED:SDL_RELEASED;e.key.keysym.sym=k;
    assert(SDL_PushEvent(&e)==0);
}
static void drain_sdl(void)
{
    SDL_Event e;while(SDL_PollEvent(&e))
        if(e.type==SDL_KEYDOWN||e.type==SDL_KEYUP)event(e.key.keysym.sym,e.type==SDL_KEYDOWN);
}
static void config_tests(void)
{
    assert(cpymo_config_ui_enter(&engine)==CPYMO_ERR_SUCC);
    expect_tap(SDLK_DOWN,1);tap(SDLK_DOWN);tap(SDLK_DOWN);
    for(int i=0;i<4;++i){step(.016f);assert(selection()==(size_t)(2+i/2));}
    tap(SDLK_UP);tap(SDLK_DOWN);tap(SDLK_UP);
    for(int i=0;i<6;++i){step(.016f);assert(selection()==(size_t)(i/2==1?3:2));}
    expect_tap(SDLK_8,3);expect_tap(SDLK_KP2,2);expect_tap(SDLK_b,3);expect_tap(SDLK_t,2);
    puts("PASS: short, repeated, opposite taps and numeric/E63 aliases retain order");
    event(SDLK_DOWN,true);event(SDLK_DOWN,true);event(SDLK_DOWN,true);
    step(.016f);assert(selection()==3);
    for(int i=0;i<4;++i){step(.1f);assert(selection()==3);}
    step(.1f);assert(selection()==4);step(.05f);assert(selection()==5);
    event(SDLK_DOWN,false);step(.016f);assert(selection()==5);
    puts("PASS: immediate first press; original 500/50 ms repeat; OS repeats filtered");
    for(int i=0;i<1000;++i)tap(SDLK_DOWN);
    for(int i=0;i<2000;++i){step(.001f);assert(selection()==(size_t)((6+i/2)%7));}
    step(.016f);assert(selection()==4);
    puts("PASS: 1000 taps retain every press/release through growth and circular reuse");
    expect_tap(SDLK_UP,3);unsigned speed=engine.gameconfig.textspeed;
    tap(SDLK_RIGHT);tap(SDLK_RIGHT);
    for(int i=0;i<4;++i){step(.016f);assert(engine.gameconfig.textspeed==(speed+1+i/2)%6);}
    tap(SDLK_LEFT);step(.016f);step(.016f);
    assert(engine.gameconfig.textspeed==(speed+1)%6);
    tap(SDLK_5);step(.016f);step(.016f);assert(engine.gameconfig.textspeed==(speed+2)%6);
    assert(cpymo_save_config_save(&engine)==CPYMO_ERR_SUCC);engine.gameconfig.textspeed=0;
    assert(cpymo_save_config_load(&engine)==CPYMO_ERR_SUCC);
    assert(engine.gameconfig.textspeed==(speed+2)%6);
    puts("PASS: real settings adjustment, confirmation, persistence and reload");
    tap(SDLK_DOWN);tap(SDLK_5);cpymo_ui_exit(&engine);
    assert(cpymo_config_ui_enter(&engine)==CPYMO_ERR_SUCC);step(.016f);assert(selection()==0);
    event(SDLK_DOWN,true);step(.016f);assert(selection()==1);
    cpymo_ui_exit(&engine);assert(cpymo_config_ui_enter(&engine)==CPYMO_ERR_SUCC);
    for(int i=0;i<20;++i){step(.1f);assert(selection()==0);}
    assert(!event(SDLK_DOWN,true));step(.6f);assert(selection()==0);
    event(SDLK_DOWN,false);step(.016f);expect_tap(SDLK_DOWN,1);
    puts("PASS: modal reset drops pending actions and quarantines held keys beyond repeat delay");
    post(SDLK_DOWN,true);post(SDLK_DOWN,false);
    SDL_Event other;memset(&other,0,sizeof(other));other.type=SDL_USEREVENT;
    assert(SDL_PushEvent(&other)==0);cpymo_s60_input_focus(false);cpymo_s60_input_focus(true);
    assert(SDL_PeepEvents(&other,1,SDL_GETEVENT,SDL_EVENTMASK(SDL_USEREVENT))==1);
    drain_sdl();step(.016f);assert(selection()==1);
    post(SDLK_DOWN,true);post(SDLK_DOWN,false);drain_sdl();step(.016f);assert(selection()==2);step(.016f);
    puts("PASS: focus loss/regain discards undelivered SDL taps; non-key events and fresh taps survive");
    event(SDLK_DOWN,true);step(.016f);assert(selection()==3);
    cpymo_s60_input_focus(false);cpymo_s60_input_focus(true);
    for(int i=0;i<20;++i){step(.1f);assert(selection()==3);}
    assert(!event(SDLK_DOWN,true));event(SDLK_DOWN,false);step(.016f);expect_tap(SDLK_DOWN,4);
    puts("PASS: resumed held key cannot repeat until real key-up and a new press");
    tap(SDLK_ESCAPE);step(.016f);assert(cpymo_ui_enabled(&engine));step(.016f);assert(!cpymo_ui_enabled(&engine));
    puts("PASS: short physical cancel still cancels on release");
    baseline();assert(cpymo_config_ui_enter(&engine)==CPYMO_ERR_SUCC);
    event(SDLK_DOWN,true);step(.016f);assert(selection()==1);
    tap(SDLK_UP);step(.6f);assert(selection()==0);step(.016f);
    event(SDLK_DOWN,false);step(.016f);cpymo_ui_exit(&engine);baseline();
    puts("PASS: fresh opposite direction wins over competing held repeat");
}
static error_t got_choice(cpymo_engine *e,int sel,uint64_t hash,bool save)
{(void)e;(void)hash;(void)save;confirmed=sel;return CPYMO_ERR_SUCC;}
static void begin_choice(void)
{
    baseline();cpymo_select_img_init(&engine.select_img);
    assert(cpymo_select_img_configuare_begin(&engine.select_img,2,cpymo_str_pure(""),
        &engine.assetloader,&engine.gameconfig)==CPYMO_ERR_SUCC);
    for(int i=0;i<2;++i)assert(cpymo_select_img_configuare_select_text(&engine.select_img,
        &engine.assetloader,&engine.gameconfig,&engine.flags,cpymo_str_pure(i?"SECOND":"FIRST"),
        true,cpymo_select_img_selection_nohint,i,16)==CPYMO_ERR_SUCC);
    engine.select_img.current_selection=0;engine.select_img.ok_callback=got_choice;confirmed=-1;
}
static void choice_step(void)
{sample();assert(cpymo_select_img_update(&engine,&engine.select_img,.016f)==CPYMO_ERR_SUCC);}
static void choice_tests(void)
{
    begin_choice();event(SDLK_RETURN,true);choice_step();assert(confirmed==-1);
    event(SDLK_RETURN,false);tap(SDLK_DOWN);choice_step();assert(confirmed==0);
    puts("PASS: observed OK-down then OK-up before Down confirms original row 0");
    begin_choice();event(SDLK_RETURN,true);choice_step();tap(SDLK_DOWN);event(SDLK_RETURN,false);
    choice_step();assert(confirmed==-1&&engine.select_img.current_selection==1);
    choice_step();assert(confirmed==-1);choice_step();assert(confirmed==1);
    puts("PASS: opposite ordering, Down before OK-up, still confirms row 1");
    begin_choice();tap(SDLK_RETURN);choice_step();assert(confirmed==-1);choice_step();assert(confirmed==0);
    puts("PASS: complete short OK tap selects a release-driven menu");
    begin_choice();post(SDLK_RETURN,true);post(SDLK_RETURN,false);
    cpymo_s60_input_focus(false);cpymo_s60_input_focus(true);drain_sdl();
    choice_step();choice_step();assert(confirmed==-1);
    post(SDLK_RETURN,true);post(SDLK_RETURN,false);drain_sdl();
    choice_step();assert(confirmed==-1);choice_step();assert(confirmed==0);
    puts("PASS: old SDL confirmation cannot select on resume; fresh confirmation works");
    baseline();cpymo_textbox tb;memset(&tb,0,sizeof(tb));tap(SDLK_RETURN);tap(SDLK_RETURN);
    int reads=0;for(int i=0;i<4;++i){sample();reads+=cpymo_textbox_wait_text_reading(&engine,.016f,&tb);}
    assert(reads==2);puts("PASS: two confirms retain separate release-driven textbox actions");
    engine.say.active=true;
    for(int i=0;i<2;++i){event(SDLK_ESCAPE,true);sample();assert(CPYMO_INPUT_JUST_PRESSED((&engine),ok)&&!engine.input.cancel);
        event(SDLK_ESCAPE,false);sample();assert(CPYMO_INPUT_JUST_RELEASED((&engine),ok));}
    engine.say.active=false;puts("PASS: dialogue cancel-to-OK retains press and release semantics");
    baseline();event(SDLK_DOWN,true);event(SDLK_8,true);sample();assert(engine.input.pressed.down);
    sample();assert(engine.input.down&&!engine.input.pressed.down);
    event(SDLK_DOWN,false);sample();assert(engine.input.down&&!CPYMO_INPUT_JUST_RELEASED((&engine),down));
    event(SDLK_8,false);sample();assert(CPYMO_INPUT_JUST_RELEASED((&engine),down));
    puts("PASS: overlapping aliases yield one logical press and final release");
}
static unsigned releases;
static error_t watch_releases(cpymo_engine *e,void *data,float dt)
{
    (void)data;(void)dt;
#define WATCH(K) releases+=CPYMO_INPUT_JUST_RELEASED(e,K)?1:0
    WATCH(up);WATCH(down);WATCH(left);WATCH(right);WATCH(ok);WATCH(cancel);
    WATCH(menu);WATCH(skip);WATCH(hide_window);WATCH(toggle_auto);WATCH(volume_down);WATCH(volume_up);
#undef WATCH
    return CPYMO_ERR_SUCC;
}
static void focus_edge_tests(void)
{
    const SDLKey buttons[]={SDLK_UP,SDLK_DOWN,SDLK_LEFT,SDLK_RIGHT,SDLK_RETURN,
        SDLK_ESCAPE,SDLK_SPACE,SDLK_LCTRL,SDLK_LSHIFT,SDLK_3,SDLK_ASTERISK,SDLK_HASH};
    void *data=NULL;baseline();assert(cpymo_ui_enter(&data,&engine,0,watch_releases,
        cpymo_ui_empty_drawer,cpymo_ui_empty_deleter)==CPYMO_ERR_SUCC);
    for(size_t i=0;i<sizeof(buttons)/sizeof(*buttons);++i){
        baseline();releases=0;event(buttons[i],true);step(.016f);
        cpymo_s60_input_focus(false);sample();assert(!CPYMO_INPUT_JUST_RELEASED((&engine),ok));
        step(.6f);assert(releases==0);cpymo_s60_input_focus(true);step(.6f);assert(releases==0);
        event(buttons[i],false);step(.016f);assert(releases==0);
        event(buttons[i],true);step(.016f);event(buttons[i],false);step(.016f);
        assert(releases==(buttons[i]==SDLK_SPACE?2u:1u));
    }
    cpymo_ui_exit(&engine);baseline();
    puts("PASS: focus/reset cannot synthesize confirmation, cancel or shortcut releases");
}
static void movie_and_softkey_tests(void)
{
    assert(cpymo_config_ui_enter(&engine)==CPYMO_ERR_SUCC);
    assert(cpymo_movie_play(&engine,cpymo_str_pure("probe"))==CPYMO_ERR_SUCC);
    step(.016f);assert(movie_starts==1);event(SDLK_DOWN,true);tap(SDLK_5);movie_finished=true;
    step(.016f);assert(cpymo_s60_movie_take_time_reset());
    for(int i=0;i<20;++i){step(.1f);assert(selection()==0);}
    event(SDLK_DOWN,false);step(.016f);expect_tap(SDLK_DOWN,1);cpymo_ui_exit(&engine);baseline();
    puts("PASS: actual movie return discards pending keys and quarantines held input");
    engine.interpreter=(cpymo_interpreter*)&movie_starts;
    tap(SDLK_SPACE);sample();assert(engine.input.menu&&!engine.input.ok);
    sample();assert(CPYMO_INPUT_JUST_RELEASED((&engine),menu)&&!engine.input.ok);
    engine.interpreter=NULL;baseline();puts("PASS: short in-game softkey retains menu-on-release");
}
int main(void)
{
    assert(SDL_Init(SDL_INIT_VIDEO)==0);
    framebuffer=SDL_CreateRGBSurface(SDL_SWSURFACE,320,240,16,0xf800,0x07e0,0x001f,0);
    assert(framebuffer);assert(cpymo_backend_font_init(NULL)==CPYMO_ERR_SUCC);
    engine.gameconfig.imagesize_w=320;engine.gameconfig.imagesize_h=240;engine.gameconfig.fontsize=16;engine.gameconfig.textspeed=3;
    memcpy(engine.gameconfig.platform,"s60v3",6);engine.assetloader.gamedir=".";engine.assetloader.game_config=&engine.gameconfig;
    baseline();config_tests();choice_tests();focus_edge_tests();movie_and_softkey_tests();
    cpymo_select_img_free(&engine.select_img);baseline();cpymo_backend_font_free();SDL_FreeSurface(framebuffer);SDL_Quit();return 0;
}
