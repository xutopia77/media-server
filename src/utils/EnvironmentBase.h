
#ifndef EnvironmentBase_H
#define EnvironmentBase_H
#include "uv11.hpp"

class EnvironmentBase{
    private:
        uv::EventLoop* m_loop = nullptr;
        EnvironmentBase(){};
    public:
        static EnvironmentBase* New(){
            EnvironmentBase* e = new EnvironmentBase();
            e->m_loop = uv::EventLoop::DefaultLoop();
            return e;
        }
        uv::EventLoop* getCtx(){
            return m_loop;
        }
        void run(){
            m_loop->run();
        }
};

#endif
