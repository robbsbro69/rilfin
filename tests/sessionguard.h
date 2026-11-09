#pragma once

#include "core/authmanager.h"

#include <QEventLoop>
#include <QTimer>

class SessionGuard
{
public:
    explicit SessionGuard(AuthManager *auth)
        : m_auth(auth)
    {
    }

    ~SessionGuard()
    {
        cleanup();
    }

    void cleanup()
    {
        if (!m_auth || !m_auth->isAuthenticated()) {
            return;
        }

        QEventLoop loop;
        QTimer timer;
        timer.setSingleShot(true);
        QObject::connect(&timer, &QTimer::timeout, &loop, &QEventLoop::quit);
        QObject::connect(m_auth, &AuthManager::logoutFinished, &loop, &QEventLoop::quit);
        m_auth->logout();
        if (m_auth->isAuthenticated()) {
            timer.start(6000);
            loop.exec();
        }
    }

private:
    AuthManager *m_auth = nullptr;
};
