#include <QCoreApplication>
#include <QDateTime>
#include <QDir>
#include <QDomDocument>
#include <QFile>
#include <QSaveFile>
#include <QStandardPaths>

#include <iostream>

namespace {
QDomElement child(QDomElement parent, const QString &tag) {
    for (QDomNode node = parent.firstChild(); !node.isNull(); node = node.nextSibling()) {
        if (node.isElement() && node.toElement().tagName() == tag)
            return node.toElement();
    }
    return {};
}

bool hasAction(const QDomElement &rule, const QString &name) {
    for (QDomNode node = rule.firstChild(); !node.isNull(); node = node.nextSibling()) {
        if (node.isElement() && node.toElement().tagName() == "action"
            && node.toElement().attribute("name").compare(name, Qt::CaseInsensitive) == 0)
            return true;
    }
    return false;
}

void removeFullscreenActions(QDomElement rule) {
    for (QDomNode node = rule.firstChild(); !node.isNull();) {
        const QDomNode next = node.nextSibling();
        if (node.isElement() && node.toElement().tagName() == "action"
            && node.toElement().attribute("name").compare("ToggleFullscreen", Qt::CaseInsensitive) == 0)
            rule.removeChild(node);
        node = next;
    }
}

bool hasElementChildren(const QDomElement &element) {
    for (QDomNode node = element.firstChild(); !node.isNull(); node = node.nextSibling()) {
        if (node.isElement())
            return true;
    }
    return false;
}
}

int main(int argc, char *argv[]) {
    QCoreApplication app(argc, argv);
    const QString configDirectory = QStandardPaths::writableLocation(QStandardPaths::HomeLocation) + "/.config/labwc";
    const QString configPath = configDirectory + "/rc.xml";
    QDir().mkpath(configDirectory);

    QDomDocument document("labwc_config");
    QFile source(configPath);
    if (source.exists()) {
        if (!source.open(QIODevice::ReadOnly) || !document.setContent(&source)) {
            std::cerr << "Nie można odczytać " << configPath.toStdString() << ". Nie zmieniam pliku.\n";
            return 1;
        }
        source.close();
        const QDomElement root = document.documentElement();
        if (root.tagName() != "labwc_config") {
            std::cerr << "Nieznany format rc.xml; nie zmieniam pliku.\n";
            return 1;
        }
        const QString backup = configDirectory + "/rc.xml.bak-" + QDateTime::currentDateTime().toString("yyyyMMdd-HHmmsszzz");
        if (!QFile::copy(configPath, backup)) {
            std::cerr << "Nie udało się utworzyć kopii " << backup.toStdString() << ".\n";
            return 1;
        }
    } else {
        document.appendChild(document.createElement("labwc_config"));
    }

    QDomElement root = document.documentElement();
    QDomElement keyboard = child(root, "keyboard");
    if (keyboard.isNull()) {
        keyboard = document.createElement("keyboard");
        root.appendChild(keyboard);
        keyboard.appendChild(document.createElement("default"));
    }
    const struct Keybind { QString key; QString action; QString command; } keybinds[] = {
        {"A-F4", "Close", {}},
        {"W-F11", "ToggleFullscreen", {}},
        {"W-t", "Execute", "foot"},
    };
    for (const Keybind &binding : keybinds) {
        for (QDomNode node = keyboard.firstChild(); !node.isNull();) {
            const QDomNode next = node.nextSibling();
            if (node.isElement() && node.toElement().tagName() == "keybind"
                && node.toElement().attribute("key").compare(binding.key, Qt::CaseInsensitive) == 0)
                keyboard.removeChild(node);
            node = next;
        }
        QDomElement keybind = document.createElement("keybind");
        keybind.setAttribute("key", binding.key);
        QDomElement action = document.createElement("action");
        action.setAttribute("name", binding.action);
        if (!binding.command.isEmpty())
            action.setAttribute("command", binding.command);
        keybind.appendChild(action);
        keyboard.appendChild(keybind);
    }

    QDomElement rules = child(root, "windowRules");
    if (rules.isNull()) {
        rules = document.createElement("windowRules");
        root.appendChild(rules);
    }
    for (QDomNode node = rules.firstChild(); !node.isNull();) {
        const QDomNode next = node.nextSibling();
        if (!node.isElement() || node.toElement().tagName() != "windowRule") {
            node = next;
            continue;
        }
        QDomElement rule = node.toElement();
        const QString identifier = rule.attribute("identifier");
        const bool oldBroadRule = identifier == "*" && hasAction(rule, "ToggleFullscreen");
        const bool oldMoonlightRule = identifier.compare("*moonlight*", Qt::CaseInsensitive) == 0;
        if (oldBroadRule || oldMoonlightRule) {
            removeFullscreenActions(rule);
            if (!hasElementChildren(rule) && rule.attributes().count() <= (rule.hasAttribute("type") ? 2 : 1))
                rules.removeChild(rule);
        }
        node = next;
    }
    for (const QString &identifier : {"*freetube*", "*pcmanfm*", "*spotify*"}) {
        QDomElement matching;
        for (QDomNode node = rules.firstChild(); !node.isNull(); node = node.nextSibling()) {
            if (node.isElement() && node.toElement().tagName() == "windowRule"
                && node.toElement().attribute("identifier") == identifier
                && node.toElement().attribute("type") == "normal") {
                matching = node.toElement();
                break;
            }
        }
        if (matching.isNull()) {
            matching = document.createElement("windowRule");
            matching.setAttribute("identifier", identifier);
            matching.setAttribute("type", "normal");
            rules.appendChild(matching);
        }
        if (!hasAction(matching, "ToggleFullscreen")) {
            QDomElement action = document.createElement("action");
            action.setAttribute("name", "ToggleFullscreen");
            matching.appendChild(action);
        }
    }

    QSaveFile output(configPath);
    if (!output.open(QIODevice::WriteOnly)) {
        std::cerr << "Nie można zapisać " << configPath.toStdString() << ".\n";
        return 1;
    }
    output.write(document.toByteArray(2));
    if (!output.commit()) {
        std::cerr << "Nie udało się bezpiecznie zapisać " << configPath.toStdString() << ".\n";
        return 1;
    }
    std::cout << "Zapisano " << configPath.toStdString() << " — zmiany po restarcie labwc.\n";
}
