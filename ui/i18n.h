#pragma once

#include <QCoreApplication>
#include <QFile>
#include <QHash>
#include <QJsonDocument>
#include <QJsonObject>
#include <QLocale>
#include <QTranslator>

namespace PirateUi {

inline const QHash<QString, QString> &englishCatalog()
{
    static const auto catalog = [] {
        QHash<QString, QString> result;
        QFile file(":/pirate/i18n/en.json");
        if (file.open(QIODevice::ReadOnly)) {
            const auto object = QJsonDocument::fromJson(file.readAll()).object();
            for (auto it = object.begin(); it != object.end(); ++it)
                result.insert(it.key(), it.value().toString());
        }
        return result;
    }();
    return catalog;
}

// Translate authored UI templates BEFORE .arg(). Never translate arbitrary
// device names, network names, paths, command arguments or user-provided data.
inline QString text(const QString &source)
{
    if (QLocale().language() == QLocale::Polish) return source;
    return englishCatalog().value(source, source);
}

class EnglishTranslator final : public QTranslator {
public:
    using QTranslator::QTranslator;
    bool isEmpty() const override { return englishCatalog().isEmpty(); }
    QString translate(const char *context, const char *source, const char *, int = -1) const override {
        if (!context || !source || QLocale().language() == QLocale::Polish) return {};
        const QByteArray name(context);
        if (name != "Launcher" && name != "SettingsPage" && name != "PirateBoxUI"
            && name != "AppTile" && !name.endsWith("::Launcher")
            && !name.endsWith("::SettingsPage") && !name.endsWith("::AppTile")) return {};
        return englishCatalog().value(QString::fromUtf8(source));
    }
};

} // namespace PirateUi
