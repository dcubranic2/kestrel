#ifndef ENGINE_H
#define ENGINE_H

class Engine
{
  public:

        Engine();
        virtual ~Engine();
        void Init();
        void Run();
        
  private:
        void InitAudio();
        void InitVideo();
        void InitKeyboard();
        
  bool m_engine=false;

};
#endif
