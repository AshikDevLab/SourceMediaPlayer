#include "app/HotkeyStore.hpp"

#include <QDir>
#include <QFileInfo>
#include <QKeySequence>
#include <QSettings>
#include <QStandardPaths>

namespace smp {

namespace {

QString defaultSettingsPath()
{
    QString base = QStandardPaths::writableLocation(QStandardPaths::AppConfigLocation);
    if (base.isEmpty()) {
        base = QDir::homePath() + QStringLiteral("/.config/SourceMediaPlayer");
    }
    return QDir(base).filePath(QStringLiteral("settings.ini"));
}

QString normalizeSequence(const QString &raw)
{
    const QString trimmed = raw.trimmed();
    if (trimmed.isEmpty()) {
        return {};
    }
    const QKeySequence seq = QKeySequence::fromString(trimmed, QKeySequence::PortableText);
    if (seq.isEmpty() || seq.count() != 1) {
        return {};
    }
    return seq.toString(QKeySequence::PortableText);
}

} // namespace

HotkeyStore::HotkeyStore(const QString &iniPath, QObject *parent)
    : QObject(parent)
    , m_filePath(iniPath.trimmed().isEmpty() ? defaultSettingsPath() : iniPath.trimmed())
{
    initDefaults();
    load();
}

void HotkeyStore::initDefaults()
{
    m_actions = {
        {QStringLiteral("playPause"), QStringLiteral("Play / Pause"), QStringLiteral("Space"), QStringLiteral("Space")},
        {QStringLiteral("seekBack"), QStringLiteral("Seek -5s"), QStringLiteral("Left"), QStringLiteral("Left")},
        {QStringLiteral("seekForward"), QStringLiteral("Seek +5s"), QStringLiteral("Right"), QStringLiteral("Right")},
        {QStringLiteral("seekBackLong"), QStringLiteral("Seek -30s"), QStringLiteral("Shift+Left"), QStringLiteral("Shift+Left")},
        {QStringLiteral("seekForwardLong"), QStringLiteral("Seek +30s"), QStringLiteral("Shift+Right"), QStringLiteral("Shift+Right")},
        {QStringLiteral("volumeUp"), QStringLiteral("Volume +5%"), QStringLiteral("Up"), QStringLiteral("Up")},
        {QStringLiteral("volumeDown"), QStringLiteral("Volume -5%"), QStringLiteral("Down"), QStringLiteral("Down")},
        {QStringLiteral("mute"), QStringLiteral("Mute / Unmute"), QStringLiteral("M"), QStringLiteral("M")},
        {QStringLiteral("fullscreen"), QStringLiteral("Toggle Fullscreen"), QStringLiteral("F"), QStringLiteral("F")},
        {QStringLiteral("library"), QStringLiteral("Cinema Library Hub"), QStringLiteral("H"), QStringLiteral("H")},
        {QStringLiteral("openFile"), QStringLiteral("Open File"), QStringLiteral("O"), QStringLiteral("O")},
        {QStringLiteral("playlist"), QStringLiteral("Playlist Drawer"), QStringLiteral("L"), QStringLiteral("L")},
        {QStringLiteral("studio"), QStringLiteral("Pro Studio Drawer"), QStringLiteral("E"), QStringLiteral("E")},
        {QStringLiteral("stats"), QStringLiteral("Live Stats HUD"), QStringLiteral("Tab"), QStringLiteral("Tab")},
        {QStringLiteral("pin"), QStringLiteral("Always on Top (Pin)"), QStringLiteral("T"), QStringLiteral("T")},
        {QStringLiteral("miniMode"), QStringLiteral("Mini-Player"), QStringLiteral("Ctrl+M"), QStringLiteral("Ctrl+M")},
        {QStringLiteral("abLoop"), QStringLiteral("Cycle A–B Loop"), QStringLiteral("R"), QStringLiteral("R")},
        {QStringLiteral("bookmark"), QStringLiteral("Add Bookmark"), QStringLiteral("B"), QStringLiteral("B")},
        {QStringLiteral("screenshot"), QStringLiteral("Take Screenshot"), QStringLiteral("Ctrl+S"), QStringLiteral("Ctrl+S")},
        {QStringLiteral("clipTrim"), QStringLiteral("Lossless Clip Trimmer"), QStringLiteral("Ctrl+E"), QStringLiteral("Ctrl+E")},
        {QStringLiteral("onlineSubtitles"), QStringLiteral("Online Subtitles"), QStringLiteral("Ctrl+Shift+S"), QStringLiteral("Ctrl+Shift+S")},
        {QStringLiteral("mediaInfo"), QStringLiteral("Media Info / Properties"), QStringLiteral("Ctrl+I"), QStringLiteral("Ctrl+I")},
        {QStringLiteral("preferences"), QStringLiteral("Preferences & Hotkeys"), QStringLiteral("Ctrl+,"), QStringLiteral("Ctrl+,")}
    };
}

void HotkeyStore::load()
{
    QSettings settings(m_filePath, QSettings::IniFormat);
    settings.beginGroup(QStringLiteral("hotkeys"));
    for (HotkeyActionSpec &spec : m_actions) {
        const QString saved = settings.value(spec.id).toString();
        const QString normalized = normalizeSequence(saved);
        if (!normalized.isEmpty()) {
            spec.sequence = normalized;
        }
    }
    settings.endGroup();
}

void HotkeyStore::save() const
{
    QDir().mkpath(QFileInfo(m_filePath).absolutePath());
    QSettings settings(m_filePath, QSettings::IniFormat);
    settings.beginGroup(QStringLiteral("hotkeys"));
    for (const HotkeyActionSpec &spec : m_actions) {
        settings.setValue(spec.id, spec.sequence);
    }
    settings.endGroup();
    settings.sync();
}

QVariantMap HotkeyStore::bindings() const
{
    QVariantMap map;
    for (const HotkeyActionSpec &spec : m_actions) {
        map.insert(spec.id, spec.sequence);
    }
    return map;
}

QVariantList HotkeyStore::actionsModel() const
{
    QVariantList list;
    list.reserve(static_cast<int>(m_actions.size()));
    for (const HotkeyActionSpec &spec : m_actions) {
        QVariantMap row;
        row.insert(QStringLiteral("id"), spec.id);
        row.insert(QStringLiteral("label"), spec.label);
        row.insert(QStringLiteral("sequence"), spec.sequence);
        row.insert(QStringLiteral("defaultSequence"), spec.defaultSequence);
        list.append(row);
    }
    return list;
}

QString HotkeyStore::sequenceFor(const QString &actionId) const
{
    for (const HotkeyActionSpec &spec : m_actions) {
        if (spec.id == actionId) {
            return spec.sequence;
        }
    }
    return {};
}

QString HotkeyStore::formatKeyEvent(int key, int modifiers) const
{
    if (key == Qt::Key_unknown
        || key == Qt::Key_Control
        || key == Qt::Key_Shift
        || key == Qt::Key_Alt
        || key == Qt::Key_Meta
        || key == Qt::Key_AltGr
        || key == Qt::Key_Super_L
        || key == Qt::Key_Super_R) {
        return {};
    }

    const int maskedMods = modifiers
        & (Qt::ControlModifier | Qt::ShiftModifier | Qt::AltModifier | Qt::MetaModifier);
    const QKeySequence seq(maskedMods | key);
    return seq.isEmpty() ? QString{} : seq.toString(QKeySequence::PortableText);
}

QString HotkeyStore::setBinding(const QString &actionId, const QString &sequence)
{
    const QString normalized = normalizeSequence(sequence);
    if (normalized.isEmpty()) {
        return QStringLiteral("Invalid key sequence");
    }

    int targetIdx = -1;
    for (int i = 0; i < static_cast<int>(m_actions.size()); ++i) {
        if (m_actions[static_cast<std::size_t>(i)].id == actionId) {
            targetIdx = i;
        } else if (m_actions[static_cast<std::size_t>(i)].sequence.compare(normalized, Qt::CaseInsensitive) == 0) {
            return QStringLiteral("Already assigned to %1")
                .arg(m_actions[static_cast<std::size_t>(i)].label);
        }
    }

    if (targetIdx < 0) {
        return QStringLiteral("Unknown action");
    }

    if (m_actions[static_cast<std::size_t>(targetIdx)].sequence == normalized) {
        return {};
    }

    m_actions[static_cast<std::size_t>(targetIdx)].sequence = normalized;
    save();
    emit bindingsChanged();
    return {};
}

void HotkeyStore::resetDefaults()
{
    bool changed = false;
    for (HotkeyActionSpec &spec : m_actions) {
        if (spec.sequence != spec.defaultSequence) {
            spec.sequence = spec.defaultSequence;
            changed = true;
        }
    }
    if (changed) {
        save();
        emit bindingsChanged();
    }
}

} // namespace smp
