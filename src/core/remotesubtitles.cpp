#include "remotesubtitles.h"

#include <QHash>
#include <QJsonObject>
#include <QStringList>

#include <algorithm>

namespace {

QString normalizedCode(const QString &language)
{
    return language.trimmed().toLower();
}

QString languageName(const QString &code)
{
    static const QHash<QString, QString> names{
        { QStringLiteral("eng"), QStringLiteral("English") },
        { QStringLiteral("jpn"), QStringLiteral("Japanese") },
        { QStringLiteral("spa"), QStringLiteral("Spanish") },
        { QStringLiteral("fre"), QStringLiteral("French") },
        { QStringLiteral("ger"), QStringLiteral("German") },
        { QStringLiteral("ita"), QStringLiteral("Italian") },
        { QStringLiteral("por"), QStringLiteral("Portuguese") },
        { QStringLiteral("rus"), QStringLiteral("Russian") },
        { QStringLiteral("kor"), QStringLiteral("Korean") },
        { QStringLiteral("chi"), QStringLiteral("Chinese") },
        { QStringLiteral("ara"), QStringLiteral("Arabic") },
        { QStringLiteral("hin"), QStringLiteral("Hindi") },
        { QStringLiteral("dut"), QStringLiteral("Dutch") },
        { QStringLiteral("swe"), QStringLiteral("Swedish") },
        { QStringLiteral("nor"), QStringLiteral("Norwegian") },
        { QStringLiteral("dan"), QStringLiteral("Danish") },
        { QStringLiteral("fin"), QStringLiteral("Finnish") },
        { QStringLiteral("pol"), QStringLiteral("Polish") },
        { QStringLiteral("tur"), QStringLiteral("Turkish") },
        { QStringLiteral("cze"), QStringLiteral("Czech") },
        { QStringLiteral("gre"), QStringLiteral("Greek") },
        { QStringLiteral("heb"), QStringLiteral("Hebrew") },
        { QStringLiteral("tha"), QStringLiteral("Thai") },
        { QStringLiteral("ind"), QStringLiteral("Indonesian") },
        { QStringLiteral("vie"), QStringLiteral("Vietnamese") },
        { QStringLiteral("ukr"), QStringLiteral("Ukrainian") },
        { QStringLiteral("hun"), QStringLiteral("Hungarian") },
        { QStringLiteral("rum"), QStringLiteral("Romanian") },
        { QStringLiteral("bul"), QStringLiteral("Bulgarian") },
        { QStringLiteral("hrv"), QStringLiteral("Croatian") },
        { QStringLiteral("srp"), QStringLiteral("Serbian") },
        { QStringLiteral("slo"), QStringLiteral("Slovak") },
        { QStringLiteral("slv"), QStringLiteral("Slovenian") },
    };
    return names.value(code, code);
}

} // namespace

QString normalizeSubtitleLanguage(const QString &language)
{
    static const QHash<QString, QString> codes{
        { QStringLiteral("en"), QStringLiteral("eng") },
        { QStringLiteral("eng"), QStringLiteral("eng") },
        { QStringLiteral("english"), QStringLiteral("eng") },
        { QStringLiteral("ja"), QStringLiteral("jpn") },
        { QStringLiteral("jpn"), QStringLiteral("jpn") },
        { QStringLiteral("japanese"), QStringLiteral("jpn") },
        { QStringLiteral("es"), QStringLiteral("spa") },
        { QStringLiteral("spa"), QStringLiteral("spa") },
        { QStringLiteral("spanish"), QStringLiteral("spa") },
        { QStringLiteral("fr"), QStringLiteral("fre") },
        { QStringLiteral("fre"), QStringLiteral("fre") },
        { QStringLiteral("fra"), QStringLiteral("fre") },
        { QStringLiteral("french"), QStringLiteral("fre") },
        { QStringLiteral("de"), QStringLiteral("ger") },
        { QStringLiteral("ger"), QStringLiteral("ger") },
        { QStringLiteral("deu"), QStringLiteral("ger") },
        { QStringLiteral("german"), QStringLiteral("ger") },
        { QStringLiteral("it"), QStringLiteral("ita") },
        { QStringLiteral("ita"), QStringLiteral("ita") },
        { QStringLiteral("italian"), QStringLiteral("ita") },
        { QStringLiteral("pt"), QStringLiteral("por") },
        { QStringLiteral("por"), QStringLiteral("por") },
        { QStringLiteral("portuguese"), QStringLiteral("por") },
        { QStringLiteral("ru"), QStringLiteral("rus") },
        { QStringLiteral("rus"), QStringLiteral("rus") },
        { QStringLiteral("russian"), QStringLiteral("rus") },
        { QStringLiteral("ko"), QStringLiteral("kor") },
        { QStringLiteral("kor"), QStringLiteral("kor") },
        { QStringLiteral("korean"), QStringLiteral("kor") },
        { QStringLiteral("zh"), QStringLiteral("chi") },
        { QStringLiteral("chi"), QStringLiteral("chi") },
        { QStringLiteral("zho"), QStringLiteral("chi") },
        { QStringLiteral("chinese"), QStringLiteral("chi") },
        { QStringLiteral("ar"), QStringLiteral("ara") },
        { QStringLiteral("ara"), QStringLiteral("ara") },
        { QStringLiteral("arabic"), QStringLiteral("ara") },
        { QStringLiteral("hi"), QStringLiteral("hin") },
        { QStringLiteral("hin"), QStringLiteral("hin") },
        { QStringLiteral("hindi"), QStringLiteral("hin") },
        { QStringLiteral("nl"), QStringLiteral("dut") },
        { QStringLiteral("dut"), QStringLiteral("dut") },
        { QStringLiteral("nld"), QStringLiteral("dut") },
        { QStringLiteral("dutch"), QStringLiteral("dut") },
        { QStringLiteral("sv"), QStringLiteral("swe") },
        { QStringLiteral("swe"), QStringLiteral("swe") },
        { QStringLiteral("swedish"), QStringLiteral("swe") },
        { QStringLiteral("no"), QStringLiteral("nor") },
        { QStringLiteral("nor"), QStringLiteral("nor") },
        { QStringLiteral("norwegian"), QStringLiteral("nor") },
        { QStringLiteral("da"), QStringLiteral("dan") },
        { QStringLiteral("dan"), QStringLiteral("dan") },
        { QStringLiteral("danish"), QStringLiteral("dan") },
        { QStringLiteral("fi"), QStringLiteral("fin") },
        { QStringLiteral("fin"), QStringLiteral("fin") },
        { QStringLiteral("finnish"), QStringLiteral("fin") },
        { QStringLiteral("pl"), QStringLiteral("pol") },
        { QStringLiteral("pol"), QStringLiteral("pol") },
        { QStringLiteral("polish"), QStringLiteral("pol") },
        { QStringLiteral("tr"), QStringLiteral("tur") },
        { QStringLiteral("tur"), QStringLiteral("tur") },
        { QStringLiteral("turkish"), QStringLiteral("tur") },
        { QStringLiteral("cs"), QStringLiteral("cze") },
        { QStringLiteral("cze"), QStringLiteral("cze") },
        { QStringLiteral("ces"), QStringLiteral("cze") },
        { QStringLiteral("czech"), QStringLiteral("cze") },
        { QStringLiteral("el"), QStringLiteral("gre") },
        { QStringLiteral("gre"), QStringLiteral("gre") },
        { QStringLiteral("ell"), QStringLiteral("gre") },
        { QStringLiteral("greek"), QStringLiteral("gre") },
        { QStringLiteral("he"), QStringLiteral("heb") },
        { QStringLiteral("heb"), QStringLiteral("heb") },
        { QStringLiteral("hebrew"), QStringLiteral("heb") },
        { QStringLiteral("th"), QStringLiteral("tha") },
        { QStringLiteral("tha"), QStringLiteral("tha") },
        { QStringLiteral("thai"), QStringLiteral("tha") },
        { QStringLiteral("id"), QStringLiteral("ind") },
        { QStringLiteral("ind"), QStringLiteral("ind") },
        { QStringLiteral("indonesian"), QStringLiteral("ind") },
        { QStringLiteral("vi"), QStringLiteral("vie") },
        { QStringLiteral("vie"), QStringLiteral("vie") },
        { QStringLiteral("vietnamese"), QStringLiteral("vie") },
        { QStringLiteral("uk"), QStringLiteral("ukr") },
        { QStringLiteral("ukr"), QStringLiteral("ukr") },
        { QStringLiteral("ukrainian"), QStringLiteral("ukr") },
        { QStringLiteral("hu"), QStringLiteral("hun") },
        { QStringLiteral("hun"), QStringLiteral("hun") },
        { QStringLiteral("hungarian"), QStringLiteral("hun") },
        { QStringLiteral("ro"), QStringLiteral("rum") },
        { QStringLiteral("rum"), QStringLiteral("rum") },
        { QStringLiteral("ron"), QStringLiteral("rum") },
        { QStringLiteral("romanian"), QStringLiteral("rum") },
        { QStringLiteral("bg"), QStringLiteral("bul") },
        { QStringLiteral("bul"), QStringLiteral("bul") },
        { QStringLiteral("bulgarian"), QStringLiteral("bul") },
        { QStringLiteral("hr"), QStringLiteral("hrv") },
        { QStringLiteral("hrv"), QStringLiteral("hrv") },
        { QStringLiteral("croatian"), QStringLiteral("hrv") },
        { QStringLiteral("sr"), QStringLiteral("srp") },
        { QStringLiteral("srp"), QStringLiteral("srp") },
        { QStringLiteral("serbian"), QStringLiteral("srp") },
        { QStringLiteral("sk"), QStringLiteral("slo") },
        { QStringLiteral("slo"), QStringLiteral("slo") },
        { QStringLiteral("slk"), QStringLiteral("slo") },
        { QStringLiteral("slovak"), QStringLiteral("slo") },
        { QStringLiteral("sl"), QStringLiteral("slv") },
        { QStringLiteral("slv"), QStringLiteral("slv") },
        { QStringLiteral("slovenian"), QStringLiteral("slv") },
    };
    const QString normalized = normalizedCode(language);
    if (normalized.isEmpty()) {
        return QString();
    }
    QString base = normalized;
    qsizetype separator = base.indexOf(QLatin1Char('-'));
    const qsizetype underscore = base.indexOf(QLatin1Char('_'));
    if (separator < 0 || (underscore >= 0 && underscore < separator)) {
        separator = underscore;
    }
    if (separator > 0) {
        base.truncate(separator);
    }
    if (codes.contains(base)) {
        return codes.value(base);
    }
    if (base.size() == 3
        && std::all_of(base.cbegin(), base.cend(),
                       [](QChar ch) { return ch.isLetter() && ch.unicode() < 128; })) {
        return base;
    }
    return QString();
}

QString subtitleLanguageLabel(const QString &code)
{
    const QString normalized = normalizedCode(code);
    if (normalized.isEmpty()) {
        return QString();
    }
    return languageName(normalized);
}

bool languageMatchesTrack(const QString &trackLanguage,
                          const QString &trackTitle,
                          const QString &preferred)
{
    const QString preferredCode = normalizeSubtitleLanguage(preferred);
    if (preferredCode.isEmpty()) {
        return false;
    }
    const QString trackCode = normalizeSubtitleLanguage(trackLanguage);
    if (!trackCode.isEmpty() && trackCode == preferredCode) {
        return true;
    }

    const QString title = trackTitle.toLower();
    const QString preferredName = subtitleLanguageLabel(preferredCode).toLower();
    if (!preferredName.isEmpty() && title.contains(preferredName)) {
        return true;
    }
    return !preferred.isEmpty() && title.contains(preferred.trimmed().toLower());
}

QVariantList parseRemoteSubtitles(const QJsonArray &items)
{
    QVariantList results;
    for (const QJsonValue &value : items) {
        const QJsonObject object = value.toObject();
        const QString id = object.value(QStringLiteral("Id")).toString();
        if (id.isEmpty()) {
            continue;
        }

        const QString provider =
            object.value(QStringLiteral("ProviderName")).toString();
        const QString name = object.value(QStringLiteral("Name")).toString();
        const QString format =
            object.value(QStringLiteral("Format")).toString().toUpper();
        const QString rawLanguage =
            object.value(QStringLiteral("ThreeLetterISOLanguageName")).toString();
        const QString language = normalizeSubtitleLanguage(rawLanguage);
        const QString languageLabel = language.isEmpty()
            ? rawLanguage
            : subtitleLanguageLabel(language);
        const double rating =
            object.value(QStringLiteral("CommunityRating")).toDouble();
        const double frameRate =
            object.value(QStringLiteral("FrameRate")).toDouble();
        const int downloads =
            object.value(QStringLiteral("DownloadCount")).toInt();
        const bool hashMatch =
            object.value(QStringLiteral("IsHashMatch")).toBool();
        const bool forced = object.value(QStringLiteral("Forced")).toBool();
        const bool hearingImpaired =
            object.value(QStringLiteral("HearingImpaired")).toBool();

        QStringList parts;
        if (!languageLabel.isEmpty()) {
            parts.append(languageLabel);
        }
        if (!provider.isEmpty()) {
            parts.append(provider);
        }
        if (!name.isEmpty() && name != provider && name != languageLabel) {
            parts.append(name);
        }
        if (!format.isEmpty()) {
            parts.append(format);
        }
        if (frameRate > 0.0) {
            parts.append(QStringLiteral("%1 fps")
                             .arg(QString::number(frameRate, 'g', 4)));
        }
        if (hashMatch) {
            parts.append(QStringLiteral("hash match"));
        }
        if (rating > 0.0) {
            parts.append(QStringLiteral("%1★")
                             .arg(QString::number(rating, 'f', 1)));
        }
        if (downloads > 0) {
            parts.append(QStringLiteral("%1 downloads").arg(downloads));
        }
        if (forced) {
            parts.append(QStringLiteral("Forced"));
        }
        if (hearingImpaired) {
            parts.append(QStringLiteral("HI"));
        }

        QVariantMap entry;
        entry.insert(QStringLiteral("id"), id);
        entry.insert(QStringLiteral("provider"), provider);
        entry.insert(QStringLiteral("name"), name);
        entry.insert(QStringLiteral("format"), format);
        entry.insert(QStringLiteral("language"), language);
        entry.insert(QStringLiteral("languageLabel"), languageLabel);
        entry.insert(QStringLiteral("frameRate"), frameRate);
        entry.insert(QStringLiteral("hashMatch"), hashMatch);
        entry.insert(QStringLiteral("rating"), rating);
        entry.insert(QStringLiteral("downloads"), downloads);
        entry.insert(QStringLiteral("label"),
                     parts.isEmpty() ? name : parts.join(QStringLiteral(" · ")));
        results.append(entry);
    }

    std::stable_sort(results.begin(), results.end(),
                     [](const QVariant &left, const QVariant &right) {
                         const QVariantMap a = left.toMap();
                         const QVariantMap b = right.toMap();
                         const bool aHash = a.value(QStringLiteral("hashMatch")).toBool();
                         const bool bHash = b.value(QStringLiteral("hashMatch")).toBool();
                         if (aHash != bHash) {
                             return aHash;
                         }
                         const double aRating =
                             a.value(QStringLiteral("rating")).toDouble();
                         const double bRating =
                             b.value(QStringLiteral("rating")).toDouble();
                         if (!qFuzzyCompare(aRating + 1.0, bRating + 1.0)) {
                             return aRating > bRating;
                         }
                         return a.value(QStringLiteral("downloads")).toInt()
                             > b.value(QStringLiteral("downloads")).toInt();
                     });
    return results;
}
