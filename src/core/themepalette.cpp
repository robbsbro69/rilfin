#include "themepalette.h"

#include <QtMath>

namespace {

QColor parseColor(const QString &hex)
{
    return QColor(hex);
}

QString formatHexRgb(const QColor &color)
{
    return color.name(QColor::HexRgb).toUpper();
}

QString formatHexArgb(const QColor &color)
{
    return color.name(QColor::HexArgb).toUpper();
}

QString pickAccentText(const QColor &accent, const QColor &themeBackground)
{
    const QList<QColor> candidates{
        themeBackground,
        QColor(QStringLiteral("#08090B")),
        QColor(QStringLiteral("#11111B")),
        QColor(QStringLiteral("#1E1E2E")),
        QColor(QStringLiteral("#EFF1F5")),
        QColor(QStringLiteral("#FFFFFF")),
    };
    QColor best = candidates.first();
    double bestRatio = 0.0;
    for (const QColor &candidate : candidates) {
        const double ratio = ThemePalette::contrastRatio(candidate, accent);
        if (ratio > bestRatio) {
            bestRatio = ratio;
            best = candidate;
        }
    }
    return formatHexRgb(best);
}

QString adjustFocusRing(const QColor &accent,
                        const QColor &background,
                        const QColor &surface,
                        bool light)
{
    if (ThemePalette::contrastRatio(accent, background) >= 3.0
        && ThemePalette::contrastRatio(accent, surface) >= 3.0) {
        return formatHexRgb(accent);
    }

    for (int step = 1; step <= 100; ++step) {
        const double factor = step / 100.0;
        const int r = light
            ? qRound(accent.red() * (1.0 - factor))
            : qRound(accent.red() + (255 - accent.red()) * factor);
        const int g = light
            ? qRound(accent.green() * (1.0 - factor))
            : qRound(accent.green() + (255 - accent.green()) * factor);
        const int b = light
            ? qRound(accent.blue() * (1.0 - factor))
            : qRound(accent.blue() + (255 - accent.blue()) * factor);
        const QColor candidate(qBound(0, r, 255),
                               qBound(0, g, 255),
                               qBound(0, b, 255));
        if (ThemePalette::contrastRatio(candidate, background) >= 3.1
            && ThemePalette::contrastRatio(candidate, surface) >= 3.1) {
            return formatHexRgb(candidate);
        }
    }
    return light ? QStringLiteral("#1E66F5") : QStringLiteral("#FFFFFF");
}

} // namespace

double ThemePalette::relativeLuminance(const QColor &color)
{
    const auto channel = [](double value) {
        return value <= 0.04045 ? value / 12.92 : qPow((value + 0.055) / 1.055, 2.4);
    };
    const double r = channel(color.redF());
    const double g = channel(color.greenF());
    const double b = channel(color.blueF());
    return 0.2126 * r + 0.7152 * g + 0.0722 * b;
}

double ThemePalette::contrastRatio(const QColor &first, const QColor &second)
{
    double l1 = relativeLuminance(first);
    double l2 = relativeLuminance(second);
    if (l1 < l2) {
        std::swap(l1, l2);
    }
    return (l1 + 0.05) / (l2 + 0.05);
}

const QList<ThemeDefinition> &ThemePalette::themes()
{
    static const QList<ThemeDefinition> list{
        {
            QStringLiteral("midnight"),
            QStringLiteral("Midnight"),
            false,
            QStringLiteral("#08090B"),
            QStringLiteral("#0D0E11"),
            QStringLiteral("#0A0B0D"),
            QStringLiteral("#111317"),
            QStringLiteral("#17191E"),
            QStringLiteral("#1E2127"),
            QStringLiteral("#252930"),
            QStringLiteral("#292D34"),
            QStringLiteral("#3A3F48"),
            QStringLiteral("#F4F4F2"),
            QStringLiteral("#A8ABB2"),
            QStringLiteral("#7E838D"),
            QStringLiteral("#4A4E56"),
            QStringLiteral("#1A1D22"),
            QStringLiteral("#24282F"),
            QStringLiteral("#A8D5B5"),
            QStringLiteral("#F2A6A6"),
            QStringLiteral("ice"),
            {
                { QStringLiteral("ice"), QStringLiteral("Ice Blue"), QStringLiteral("#D4E4F7") },
                { QStringLiteral("frost"), QStringLiteral("Frost"), QStringLiteral("#93C5FD") },
                { QStringLiteral("silver"), QStringLiteral("Silver"), QStringLiteral("#E4E4E7") },
                { QStringLiteral("mint"), QStringLiteral("Mint"), QStringLiteral("#A7F3D0") },
                { QStringLiteral("amber"), QStringLiteral("Amber"), QStringLiteral("#FDE68A") },
                { QStringLiteral("coral"), QStringLiteral("Coral"), QStringLiteral("#FCA5A5") },
            },
        },
        {
            QStringLiteral("catppuccin-mocha"),
            QStringLiteral("Catppuccin Mocha"),
            false,
            QStringLiteral("#1E1E2E"),
            QStringLiteral("#181825"),
            QStringLiteral("#11111B"),
            QStringLiteral("#181825"),
            QStringLiteral("#313244"),
            QStringLiteral("#45475A"),
            QStringLiteral("#585B70"),
            QStringLiteral("#313244"),
            QStringLiteral("#45475A"),
            QStringLiteral("#CDD6F4"),
            QStringLiteral("#BAC2DE"),
            QStringLiteral("#7F849C"),
            QStringLiteral("#585B70"),
            QStringLiteral("#313244"),
            QStringLiteral("#45475A"),
            QStringLiteral("#A6E3A1"),
            QStringLiteral("#F38BA8"),
            QStringLiteral("mauve"),
            {
                { QStringLiteral("mauve"), QStringLiteral("Mauve"), QStringLiteral("#CBA6F7") },
                { QStringLiteral("lavender"), QStringLiteral("Lavender"), QStringLiteral("#B4BEFE") },
                { QStringLiteral("blue"), QStringLiteral("Blue"), QStringLiteral("#89B4FA") },
                { QStringLiteral("sapphire"), QStringLiteral("Sapphire"), QStringLiteral("#74C7EC") },
                { QStringLiteral("sky"), QStringLiteral("Sky"), QStringLiteral("#89DCEB") },
                { QStringLiteral("teal"), QStringLiteral("Teal"), QStringLiteral("#94E2D5") },
                { QStringLiteral("green"), QStringLiteral("Green"), QStringLiteral("#A6E3A1") },
                { QStringLiteral("yellow"), QStringLiteral("Yellow"), QStringLiteral("#F9E2AF") },
                { QStringLiteral("peach"), QStringLiteral("Peach"), QStringLiteral("#FAB387") },
                { QStringLiteral("maroon"), QStringLiteral("Maroon"), QStringLiteral("#EBA0AC") },
                { QStringLiteral("red"), QStringLiteral("Red"), QStringLiteral("#F38BA8") },
                { QStringLiteral("pink"), QStringLiteral("Pink"), QStringLiteral("#F5C2E7") },
                { QStringLiteral("flamingo"), QStringLiteral("Flamingo"), QStringLiteral("#F2CDCD") },
                { QStringLiteral("rosewater"), QStringLiteral("Rosewater"), QStringLiteral("#F5E0DC") },
            },
        },
        {
            QStringLiteral("catppuccin-macchiato"),
            QStringLiteral("Catppuccin Macchiato"),
            false,
            QStringLiteral("#24273A"),
            QStringLiteral("#1E2030"),
            QStringLiteral("#181926"),
            QStringLiteral("#1E2030"),
            QStringLiteral("#363A4F"),
            QStringLiteral("#494D64"),
            QStringLiteral("#5B6078"),
            QStringLiteral("#363A4F"),
            QStringLiteral("#494D64"),
            QStringLiteral("#CAD3F5"),
            QStringLiteral("#B8C0E0"),
            QStringLiteral("#8087A2"),
            QStringLiteral("#5B6078"),
            QStringLiteral("#363A4F"),
            QStringLiteral("#494D64"),
            QStringLiteral("#A6DA95"),
            QStringLiteral("#ED8796"),
            QStringLiteral("mauve"),
            {
                { QStringLiteral("mauve"), QStringLiteral("Mauve"), QStringLiteral("#C6A0F6") },
                { QStringLiteral("lavender"), QStringLiteral("Lavender"), QStringLiteral("#B7BDF8") },
                { QStringLiteral("blue"), QStringLiteral("Blue"), QStringLiteral("#8AADF4") },
                { QStringLiteral("sapphire"), QStringLiteral("Sapphire"), QStringLiteral("#7DC4E4") },
                { QStringLiteral("sky"), QStringLiteral("Sky"), QStringLiteral("#91D7E3") },
                { QStringLiteral("teal"), QStringLiteral("Teal"), QStringLiteral("#8BD5CA") },
                { QStringLiteral("green"), QStringLiteral("Green"), QStringLiteral("#A6DA95") },
                { QStringLiteral("yellow"), QStringLiteral("Yellow"), QStringLiteral("#EED49F") },
                { QStringLiteral("peach"), QStringLiteral("Peach"), QStringLiteral("#F5A97F") },
                { QStringLiteral("maroon"), QStringLiteral("Maroon"), QStringLiteral("#EE99A0") },
                { QStringLiteral("red"), QStringLiteral("Red"), QStringLiteral("#ED8796") },
                { QStringLiteral("pink"), QStringLiteral("Pink"), QStringLiteral("#F5BDE6") },
                { QStringLiteral("flamingo"), QStringLiteral("Flamingo"), QStringLiteral("#F0C6C6") },
                { QStringLiteral("rosewater"), QStringLiteral("Rosewater"), QStringLiteral("#F4DBD6") },
            },
        },
        {
            QStringLiteral("catppuccin-latte"),
            QStringLiteral("Catppuccin Latte"),
            true,
            QStringLiteral("#EFF1F5"),
            QStringLiteral("#E6E9EF"),
            QStringLiteral("#E6E9EF"),
            QStringLiteral("#F8F9FC"),
            QStringLiteral("#E6E9EF"),
            QStringLiteral("#CCD0DA"),
            QStringLiteral("#BCC0CC"),
            QStringLiteral("#CCD0DA"),
            QStringLiteral("#ACB0BE"),
            QStringLiteral("#4C4F69"),
            QStringLiteral("#5C5F77"),
            QStringLiteral("#6C6F85"),
            QStringLiteral("#9CA0B0"),
            QStringLiteral("#E6E9EF"),
            QStringLiteral("#CCD0DA"),
            QStringLiteral("#40A02B"),
            QStringLiteral("#D20F39"),
            QStringLiteral("mauve"),
            {
                { QStringLiteral("mauve"), QStringLiteral("Mauve"), QStringLiteral("#8839EF") },
                { QStringLiteral("blue"), QStringLiteral("Blue"), QStringLiteral("#1E66F5") },
                { QStringLiteral("lavender"), QStringLiteral("Lavender"), QStringLiteral("#7287FD") },
                { QStringLiteral("sapphire"), QStringLiteral("Sapphire"), QStringLiteral("#209FB5") },
                { QStringLiteral("sky"), QStringLiteral("Sky"), QStringLiteral("#04A5E5") },
                { QStringLiteral("teal"), QStringLiteral("Teal"), QStringLiteral("#179299") },
                { QStringLiteral("green"), QStringLiteral("Green"), QStringLiteral("#40A02B") },
                { QStringLiteral("yellow"), QStringLiteral("Yellow"), QStringLiteral("#DF8E1D") },
                { QStringLiteral("peach"), QStringLiteral("Peach"), QStringLiteral("#FE640B") },
                { QStringLiteral("maroon"), QStringLiteral("Maroon"), QStringLiteral("#E64553") },
                { QStringLiteral("red"), QStringLiteral("Red"), QStringLiteral("#D20F39") },
                { QStringLiteral("pink"), QStringLiteral("Pink"), QStringLiteral("#EA76CB") },
                { QStringLiteral("flamingo"), QStringLiteral("Flamingo"), QStringLiteral("#DD7878") },
                { QStringLiteral("rosewater"), QStringLiteral("Rosewater"), QStringLiteral("#DC8A78") },
            },
        },
        {
            QStringLiteral("tokyo-night"),
            QStringLiteral("Tokyo Night"),
            false,
            QStringLiteral("#1A1B26"),
            QStringLiteral("#16161E"),
            QStringLiteral("#16161E"),
            QStringLiteral("#16161E"),
            QStringLiteral("#24283B"),
            QStringLiteral("#292E42"),
            QStringLiteral("#3B4261"),
            QStringLiteral("#292E42"),
            QStringLiteral("#3B4261"),
            QStringLiteral("#C0CAF5"),
            QStringLiteral("#A9B1D6"),
            QStringLiteral("#737AA2"),
            QStringLiteral("#565F89"),
            QStringLiteral("#24283B"),
            QStringLiteral("#292E42"),
            QStringLiteral("#9ECE6A"),
            QStringLiteral("#F7768E"),
            QStringLiteral("blue"),
            {
                { QStringLiteral("blue"), QStringLiteral("Blue"), QStringLiteral("#7AA2F7") },
                { QStringLiteral("cyan"), QStringLiteral("Cyan"), QStringLiteral("#7DCFFF") },
                { QStringLiteral("magenta"), QStringLiteral("Magenta"), QStringLiteral("#BB9AF7") },
                { QStringLiteral("purple"), QStringLiteral("Purple"), QStringLiteral("#9D7CD8") },
                { QStringLiteral("teal"), QStringLiteral("Teal"), QStringLiteral("#73DACA") },
                { QStringLiteral("green"), QStringLiteral("Green"), QStringLiteral("#9ECE6A") },
                { QStringLiteral("yellow"), QStringLiteral("Yellow"), QStringLiteral("#E0AF68") },
                { QStringLiteral("orange"), QStringLiteral("Orange"), QStringLiteral("#FF9E64") },
            },
        },
        {
            QStringLiteral("gruvbox-dark"),
            QStringLiteral("Gruvbox Dark"),
            false,
            QStringLiteral("#282828"),
            QStringLiteral("#1D2021"),
            QStringLiteral("#1D2021"),
            QStringLiteral("#1D2021"),
            QStringLiteral("#3C3836"),
            QStringLiteral("#504945"),
            QStringLiteral("#665C54"),
            QStringLiteral("#3C3836"),
            QStringLiteral("#504945"),
            QStringLiteral("#EBDBB2"),
            QStringLiteral("#D5C4A1"),
            QStringLiteral("#A89984"),
            QStringLiteral("#665C54"),
            QStringLiteral("#3C3836"),
            QStringLiteral("#504945"),
            QStringLiteral("#B8BB26"),
            QStringLiteral("#FB4934"),
            QStringLiteral("yellow"),
            {
                { QStringLiteral("yellow"), QStringLiteral("Yellow"), QStringLiteral("#FABD2F") },
                { QStringLiteral("orange"), QStringLiteral("Orange"), QStringLiteral("#FE8019") },
                { QStringLiteral("red"), QStringLiteral("Red"), QStringLiteral("#FB4934") },
                { QStringLiteral("green"), QStringLiteral("Green"), QStringLiteral("#B8BB26") },
                { QStringLiteral("aqua"), QStringLiteral("Aqua"), QStringLiteral("#8EC07C") },
                { QStringLiteral("blue"), QStringLiteral("Blue"), QStringLiteral("#83A598") },
                { QStringLiteral("purple"), QStringLiteral("Purple"), QStringLiteral("#D3869B") },
            },
        },
        {
            QStringLiteral("nord"),
            QStringLiteral("Nord"),
            false,
            QStringLiteral("#2E3440"),
            QStringLiteral("#292E39"),
            QStringLiteral("#292E39"),
            QStringLiteral("#3B4252"),
            QStringLiteral("#434C5E"),
            QStringLiteral("#4C566A"),
            QStringLiteral("#5A657D"),
            QStringLiteral("#434C5E"),
            QStringLiteral("#4C566A"),
            QStringLiteral("#ECEFF4"),
            QStringLiteral("#D8DEE9"),
            QStringLiteral("#9BA6B8"),
            QStringLiteral("#616E88"),
            QStringLiteral("#3B4252"),
            QStringLiteral("#434C5E"),
            QStringLiteral("#A3BE8C"),
            QStringLiteral("#BF616A"),
            QStringLiteral("frost-cyan"),
            {
                { QStringLiteral("frost-cyan"), QStringLiteral("Frost Cyan"), QStringLiteral("#88C0D0") },
                { QStringLiteral("frost-teal"), QStringLiteral("Frost Teal"), QStringLiteral("#8FBCBB") },
                { QStringLiteral("frost-blue"), QStringLiteral("Frost Blue"), QStringLiteral("#81A1C1") },
                { QStringLiteral("aurora-green"), QStringLiteral("Aurora Green"), QStringLiteral("#A3BE8C") },
                { QStringLiteral("aurora-yellow"), QStringLiteral("Aurora Yellow"), QStringLiteral("#EBCB8B") },
                { QStringLiteral("aurora-orange"), QStringLiteral("Aurora Orange"), QStringLiteral("#D08770") },
                { QStringLiteral("aurora-purple"), QStringLiteral("Aurora Purple"), QStringLiteral("#B48EAD") },
            },
        },
        {
            QStringLiteral("rose-pine"),
            QStringLiteral("Rosé Pine"),
            false,
            QStringLiteral("#191724"),
            QStringLiteral("#1F1D2E"),
            QStringLiteral("#1F1D2E"),
            QStringLiteral("#1F1D2E"),
            QStringLiteral("#26233A"),
            QStringLiteral("#403D52"),
            QStringLiteral("#524F67"),
            QStringLiteral("#26233A"),
            QStringLiteral("#403D52"),
            QStringLiteral("#E0DEF4"),
            QStringLiteral("#908CAA"),
            QStringLiteral("#797593"),
            QStringLiteral("#6E6A86"),
            QStringLiteral("#26233A"),
            QStringLiteral("#403D52"),
            QStringLiteral("#9CCFD8"),
            QStringLiteral("#EB6F92"),
            QStringLiteral("iris"),
            {
                { QStringLiteral("iris"), QStringLiteral("Iris"), QStringLiteral("#C4A7E7") },
                { QStringLiteral("foam"), QStringLiteral("Foam"), QStringLiteral("#9CCFD8") },
                { QStringLiteral("rose"), QStringLiteral("Rose"), QStringLiteral("#EBBCBA") },
                { QStringLiteral("gold"), QStringLiteral("Gold"), QStringLiteral("#F6C177") },
                { QStringLiteral("pine"), QStringLiteral("Pine"), QStringLiteral("#31748F") },
                { QStringLiteral("love"), QStringLiteral("Love"), QStringLiteral("#EB6F92") },
            },
        },
    };
    return list;
}

ThemeDefinition ThemePalette::themeById(const QString &themeId)
{
    const QString normalized = themeId.trimmed().toLower();
    for (const ThemeDefinition &theme : themes()) {
        if (theme.id == normalized) {
            return theme;
        }
    }
    return themes().first();
}

QVariantList ThemePalette::themeListVariant()
{
    QVariantList result;
    for (const ThemeDefinition &theme : themes()) {
        QVariantMap map;
        map.insert(QStringLiteral("id"), theme.id);
        map.insert(QStringLiteral("name"), theme.name);
        map.insert(QStringLiteral("light"), theme.light);
        map.insert(QStringLiteral("background"), theme.background);
        map.insert(QStringLiteral("surface"), theme.surface);
        map.insert(QStringLiteral("surfaceRaised"), theme.surfaceRaised);
        map.insert(QStringLiteral("hairline"), theme.hairline);
        map.insert(QStringLiteral("textPrimary"), theme.textPrimary);
        map.insert(QStringLiteral("textSecondary"), theme.textSecondary);
        map.insert(QStringLiteral("defaultAccent"), theme.defaultAccent);
        QString defaultAccentColor = theme.accents.isEmpty()
            ? theme.textPrimary : theme.accents.first().color;
        for (const ThemeAccent &accent : theme.accents) {
            if (accent.id == theme.defaultAccent) {
                defaultAccentColor = accent.color;
                break;
            }
        }
        map.insert(QStringLiteral("accent"), defaultAccentColor);
        result.append(map);
    }
    return result;
}

QVariantList ThemePalette::accentsVariant(const QString &themeId)
{
    const ThemeDefinition theme = themeById(themeId);
    QVariantList list;
    for (const ThemeAccent &accent : theme.accents) {
        QVariantMap map;
        map.insert(QStringLiteral("id"), accent.id);
        map.insert(QStringLiteral("name"), accent.name);
        map.insert(QStringLiteral("color"), accent.color);
        list.append(map);
    }
    return list;
}

QVariantMap ThemePalette::resolve(const QString &themeId,
                                  const QString &accentId,
                                  const QString &backdropDimming)
{
    const ThemeDefinition theme = themeById(themeId);
    ThemeAccent chosen = theme.accents.first();
    const QString normalizedAccent = accentId.trimmed().toLower();
    for (const ThemeAccent &accent : theme.accents) {
        if (accent.id == normalizedAccent) {
            chosen = accent;
            break;
        }
    }

    const QColor bgColor = parseColor(theme.background);
    const QColor surfaceColor = parseColor(theme.surface);
    const QColor accentColor = parseColor(chosen.color);
    const QString accentText = pickAccentText(accentColor, bgColor);
    const QString focusRing = adjustFocusRing(accentColor, bgColor, surfaceColor, theme.light);

    QColor accentSurface = accentColor;
    accentSurface.setAlphaF(theme.light ? 0.16 : 0.18);

    QString scrimSoft = QStringLiteral("#99000000");
    QString scrimMedium = QStringLiteral("#CC000000");
    const QString dim = backdropDimming.trimmed().toLower();
    if (dim == QStringLiteral("light")) {
        scrimSoft = theme.light ? QStringLiteral("#8C11111B") : QStringLiteral("#66000000");
        scrimMedium = theme.light ? QStringLiteral("#BF11111B") : QStringLiteral("#99000000");
    } else if (dim == QStringLiteral("strong")) {
        scrimSoft = theme.light ? QStringLiteral("#BF11111B") : QStringLiteral("#BF000000");
        scrimMedium = theme.light ? QStringLiteral("#EB11111B") : QStringLiteral("#EB000000");
    } else {
        scrimSoft = theme.light ? QStringLiteral("#A611111B") : QStringLiteral("#99000000");
        scrimMedium = theme.light ? QStringLiteral("#D911111B") : QStringLiteral("#CC000000");
    }

    QVariantMap tokens;
    tokens.insert(QStringLiteral("themeId"), theme.id);
    tokens.insert(QStringLiteral("themeName"), theme.name);
    tokens.insert(QStringLiteral("accentId"), chosen.id);
    tokens.insert(QStringLiteral("accentName"), chosen.name);
    tokens.insert(QStringLiteral("light"), theme.light);
    tokens.insert(QStringLiteral("background"), theme.background);
    tokens.insert(QStringLiteral("backgroundElevated"), theme.backgroundElevated);
    tokens.insert(QStringLiteral("navRailBackground"), theme.navRailBackground);
    tokens.insert(QStringLiteral("surface"), theme.surface);
    tokens.insert(QStringLiteral("surfaceRaised"), theme.surfaceRaised);
    tokens.insert(QStringLiteral("surfaceHover"), theme.surfaceHover);
    tokens.insert(QStringLiteral("surfaceActive"), theme.surfaceActive);
    tokens.insert(QStringLiteral("hairline"), theme.hairline);
    tokens.insert(QStringLiteral("line"), theme.hairline);
    tokens.insert(QStringLiteral("lineStrong"), theme.lineStrong);
    tokens.insert(QStringLiteral("textPrimary"), theme.textPrimary);
    tokens.insert(QStringLiteral("textSecondary"), theme.textSecondary);
    tokens.insert(QStringLiteral("textTertiary"), theme.textTertiary);
    tokens.insert(QStringLiteral("textDisabled"), theme.textDisabled);
    tokens.insert(QStringLiteral("accent"), chosen.color);
    tokens.insert(QStringLiteral("accentText"), accentText);
    tokens.insert(QStringLiteral("accentSurface"), formatHexArgb(accentSurface));
    tokens.insert(QStringLiteral("focusRing"), focusRing);
    tokens.insert(QStringLiteral("focus"), focusRing);
    tokens.insert(QStringLiteral("progressTrack"),
                  theme.light ? QStringLiteral("#40000000") : QStringLiteral("#40FFFFFF"));
    tokens.insert(QStringLiteral("progressTrackOnLight"),
                  QStringLiteral("#33000000"));
    tokens.insert(QStringLiteral("progressFill"), chosen.color);
    tokens.insert(QStringLiteral("scrim"), QStringLiteral("#000000"));
    tokens.insert(QStringLiteral("scrimTransparent"), QStringLiteral("#00000000"));
    tokens.insert(QStringLiteral("scrimSoft"), scrimSoft);
    tokens.insert(QStringLiteral("scrimMedium"), scrimMedium);
    tokens.insert(QStringLiteral("playerGradientStrong"), QStringLiteral("#99000000"));
    tokens.insert(QStringLiteral("heroTextPrimary"), QStringLiteral("#F4F4F2"));
    tokens.insert(QStringLiteral("heroTextSecondary"), QStringLiteral("#D0D4DC"));
    tokens.insert(QStringLiteral("heroTextTertiary"), QStringLiteral("#9CA3AF"));
    tokens.insert(QStringLiteral("posterHairline"),
                  theme.light ? QStringLiteral("#24000000") : QStringLiteral("#14FFFFFF"));
    tokens.insert(QStringLiteral("pillBackground"), QStringLiteral("#66000000"));
    tokens.insert(QStringLiteral("skeleton"), theme.skeleton);
    tokens.insert(QStringLiteral("skeletonHighlight"), theme.skeletonHighlight);
    tokens.insert(QStringLiteral("success"), theme.success);
    tokens.insert(QStringLiteral("danger"), theme.danger);
    return tokens;
}
