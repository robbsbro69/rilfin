#include "core/configstore.h"
#include "core/themepalette.h"

#include <QColor>
#include <QCoreApplication>
#include <QTemporaryDir>
#include <QTextStream>

namespace {

QTextStream &out()
{
    static QTextStream stream(stdout);
    return stream;
}

QTextStream &err()
{
    static QTextStream stream(stderr);
    return stream;
}

int fail(const QString &name, const QString &detail)
{
    err() << name << ": FAIL (" << detail << ")" << Qt::endl;
    return 1;
}

bool checkContrast(const QString &label, const QColor &fg, const QColor &bg, double minimum)
{
    const double ratio = ThemePalette::contrastRatio(fg, bg);
    if (ratio < minimum) {
        err() << "WCAG FAIL " << label << ": " << ratio << ":1 (required >= " << minimum
              << ":1, fg=" << fg.name() << ", bg=" << bg.name() << ")" << Qt::endl;
        return false;
    }
    return true;
}

} // namespace

int main(int argc, char *argv[])
{
    QCoreApplication app(argc, argv);

    const QList<ThemeDefinition> &themes = ThemePalette::themes();
    if (themes.size() != 8) {
        return fail(QStringLiteral("theme count"), QString::number(themes.size()));
    }

    int checkedPairs = 0;
    for (const ThemeDefinition &theme : themes) {
        if (theme.accents.isEmpty()) {
            return fail(theme.id, QStringLiteral("no accents defined"));
        }
        for (const ThemeAccent &accent : theme.accents) {
            const QVariantMap tokens = ThemePalette::resolve(theme.id, accent.id);
            const QColor background(tokens.value(QStringLiteral("background")).toString());
            const QColor surface(tokens.value(QStringLiteral("surface")).toString());
            const QColor textPrimary(tokens.value(QStringLiteral("textPrimary")).toString());
            const QColor textSecondary(tokens.value(QStringLiteral("textSecondary")).toString());
            const QColor textTertiary(tokens.value(QStringLiteral("textTertiary")).toString());
            const QColor accentColor(tokens.value(QStringLiteral("accent")).toString());
            const QColor accentText(tokens.value(QStringLiteral("accentText")).toString());
            const QColor focusRing(tokens.value(QStringLiteral("focusRing")).toString());

            const QString prefix = theme.id + QStringLiteral("/") + accent.id + QStringLiteral(" ");
            if (!checkContrast(prefix + QStringLiteral("textPrimary/background"),
                               textPrimary, background, 7.0)) {
                return 1;
            }
            if (!checkContrast(prefix + QStringLiteral("textPrimary/surface"),
                               textPrimary, surface, 7.0)) {
                return 1;
            }
            if (!checkContrast(prefix + QStringLiteral("textSecondary/background"),
                               textSecondary, background, 4.5)) {
                return 1;
            }
            if (!checkContrast(prefix + QStringLiteral("textSecondary/surface"),
                               textSecondary, surface, 4.5)) {
                return 1;
            }
            if (!checkContrast(prefix + QStringLiteral("textTertiary/background"),
                               textTertiary, background, 3.0)) {
                return 1;
            }
            if (!checkContrast(prefix + QStringLiteral("textTertiary/surface"),
                               textTertiary, surface, 3.0)) {
                return 1;
            }
            if (!checkContrast(prefix + QStringLiteral("accentText/accent"),
                               accentText, accentColor, 4.5)) {
                return 1;
            }
            if (!checkContrast(prefix + QStringLiteral("focusRing/background"),
                               focusRing, background, 3.0)) {
                return 1;
            }
            ++checkedPairs;
        }
    }
    out() << "wcag contrast across " << themes.size() << " themes and "
          << checkedPairs << " theme/accent combinations: ok" << Qt::endl;

    QTemporaryDir tempDir;
    if (!tempDir.isValid()) {
        return fail(QStringLiteral("temp dir"), QStringLiteral("invalid"));
    }
    qputenv("XDG_CONFIG_HOME", tempDir.path().toUtf8());

    ConfigStore config;
    if (config.theme() != QStringLiteral("midnight")
        || config.accentColor() != QStringLiteral("ice")) {
        return fail(QStringLiteral("default theme"), config.theme() + QStringLiteral("/") + config.accentColor());
    }

    config.setTheme(QStringLiteral("catppuccin-mocha"));
    if (config.theme() != QStringLiteral("catppuccin-mocha")
        || config.accentColor() != QStringLiteral("mauve")) {
        return fail(QStringLiteral("switch theme default accent"),
                    config.theme() + QStringLiteral("/") + config.accentColor());
    }
    config.setAccentColor(QStringLiteral("sapphire"));
    if (config.accentColor() != QStringLiteral("sapphire")) {
        return fail(QStringLiteral("set accent"), config.accentColor());
    }
    if (!config.save()) {
        return fail(QStringLiteral("save theme"), QStringLiteral("save failed"));
    }

    ConfigStore reloaded;
    if (reloaded.theme() != QStringLiteral("catppuccin-mocha")
        || reloaded.accentColor() != QStringLiteral("sapphire")) {
        return fail(QStringLiteral("reload theme"),
                    reloaded.theme() + QStringLiteral("/") + reloaded.accentColor());
    }
    reloaded.setInterfaceScale(125);
    reloaded.setPosterSize(QStringLiteral("large"));
    reloaded.setCornerStyle(QStringLiteral("extra-rounded"));
    reloaded.setShowTitlesUnderPosters(false);
    reloaded.setHomeHeroAutoRotate(false);
    reloaded.setBackdropDimming(QStringLiteral("strong"));
    reloaded.setReduceMotion(true);
    reloaded.setScrollSpeed(QStringLiteral("fast"));
    if (!reloaded.save()) {
        return fail(QStringLiteral("save appearance"), QStringLiteral("save failed"));
    }
    {
        ConfigStore checkReloaded;
        if (checkReloaded.interfaceScale() != 125
            || checkReloaded.posterSize() != QStringLiteral("large")
            || checkReloaded.cornerStyle() != QStringLiteral("extra-rounded")
            || checkReloaded.showTitlesUnderPosters() != false
            || checkReloaded.homeHeroAutoRotate() != false
            || checkReloaded.backdropDimming() != QStringLiteral("strong")
            || checkReloaded.reduceMotion() != true
            || checkReloaded.scrollSpeed() != QStringLiteral("fast")) {
            return fail(QStringLiteral("reload appearance"), QStringLiteral("mismatch"));
        }
        checkReloaded.resetAppearance();
        if (checkReloaded.theme() != QStringLiteral("midnight")
            || checkReloaded.accentColor() != QStringLiteral("ice")
            || checkReloaded.interfaceScale() != 100
            || checkReloaded.posterSize() != QStringLiteral("medium")
            || checkReloaded.cornerStyle() != QStringLiteral("rounded")
            || checkReloaded.showTitlesUnderPosters() != true
            || checkReloaded.homeHeroAutoRotate() != true
            || checkReloaded.backdropDimming() != QStringLiteral("normal")
            || checkReloaded.reduceMotion() != false
            || checkReloaded.scrollSpeed() != QStringLiteral("normal")) {
            return fail(QStringLiteral("reset appearance"), QStringLiteral("mismatch"));
        }
    }
    out() << "theme and appearance persistence: ok" << Qt::endl;
    return 0;
}
