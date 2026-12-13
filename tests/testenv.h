#pragma once

#include <QByteArray>
#include <QString>
#include <QtGlobal>

// Test credentials come from RILFIN_TEST_USER / RILFIN_TEST_PASS. The
// historic REEL_* names are still accepted so existing shells and CI setups
// keep working after the rename.
inline QString testUser()
{
    const QByteArray modern = qgetenv("RILFIN_TEST_USER");
    return modern.isEmpty() ? qEnvironmentVariable("REEL_TEST_USER")
                            : QString::fromLocal8Bit(modern);
}

inline QString testPass()
{
    const QByteArray modern = qgetenv("RILFIN_TEST_PASS");
    return modern.isEmpty() ? qEnvironmentVariable("REEL_TEST_PASS")
                            : QString::fromLocal8Bit(modern);
}
