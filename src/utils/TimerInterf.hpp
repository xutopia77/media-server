#ifndef ASIO_TIMER_HPP
#define ASIO_TIMER_HPP
#include "Timer.hpp"
#include "logger.hpp"
#include <stdint.h>
#include "EnvironmentBase.h"

// Timer mixin: inherit to get a periodic on_timer() callback driven by a
// uv::Timer owned by this base. Conventions:
// - the base destructor stops the timer, so derived destructors always run
//   before it and no derived state is touched afterwards;
// - a class that needs several timers should hold uv::Timer members instead
//   of inheriting this base multiple times.
class TimerInterface {
public:
    TimerInterface(EnvironmentBase *_env, uint32_t timeout_ms) : m_env(_env), m_timeout_ms(timeout_ms) {}

    virtual ~TimerInterface() {
        stop_timer();
    }

public:
    virtual void on_timer() = 0;
    EnvironmentBase* get_env() const { return m_env; }

public:
    void start_timer() {
        if (m_running) { return; } // double-start would leak the old timer
        m_running = true;
        m_timer = new uv::Timer(m_env->getCtx(), 0, m_timeout_ms, [this](uv::Timer *) { this->on_timer(); });
        m_timer->start();
    }

    void stop_timer() {
        if (!m_running) { return; }
        m_running = false;
        if (m_timer) {
            // close() is async: its callback deletes the timer object, so
            // drop our pointer now and never touch m_timer afterwards.
            m_timer->close([](uv::Timer* _timer){
                delete _timer;
            });
            m_timer = nullptr;
        }
    }
    void update_timeout(uint32_t timeout_ms) {
        m_timeout_ms = timeout_ms;
        if (m_timer) {
            m_timer->setTimerRepeat(timeout_ms);
        }
    }

private:
    uv::Timer *m_timer = nullptr;
    EnvironmentBase *m_env = nullptr;
    uint32_t m_timeout_ms;
    bool m_running = false;
};

#endif
