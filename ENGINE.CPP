#include"engine.h"
#include<allegro.h>

Engine::Engine()
{
  m_engine=true;
}
Engine::~Engine()
{
  m_engine=false;
}
void Engine::Init()
{
        allegro_init();

        InitAudio();
        InitVideo();
        InitKeyboard();

}
void Engine::Run()
{
        int i=0;
        i++;
}
void Engine::InitAudio()
{}
void Engine::InitVideo()
{
    set_color_depth(8);

    if(set_gfx_mode(GFX_AUTODETECT,640,480,0,0)!=0) {
        allegro_message("Cannot initialize graphics mode!\n");
        exit(2);
    }

}

void Engine::InitKeyboard()
{
    install_keyboard();
}
