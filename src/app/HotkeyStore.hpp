#pragma once

#include <QObject>
#include <QString>
#include <QVariantList>
#include <QVariantMap>

#include <vector>

namespace smp {

struct HotkeyActionSpec {
    QString id;
    QString label;
    QString defaultSequence;
    QString sequence;
};

/**
 * INI-backed customizable keyboard shortcut manager with portable Qt key normalization
 * and conflict detection.
 */
class HotkeyStore : public QObject {
    Q_OBJECT

    Q_PROPERTY(QVariantMap bindings READ bindings NOTIFY bindingsChanged)
    Q_PROPERTY(QVariantList actionsModel READ actionsModel NOTIFY bindingsChanged)

public:
    explicit HotkeyStore(const QString &iniPath = {}, QObject *parent = nullptr);
    ~HotkeyStore() override = default;

    HotkeyStore(const HotkeyStore &) = delete;
    HotkeyStore &operator=(const HotkeyStore &) = delete;

    [[nodiscard]] QVariantMap bindings() const;
    [[nodiscard]] QVariantList actionsModel() const;

    [[nodiscard]] Q_INVOKABLE QString sequenceFor(const QString &actionId) const;
    [[nodiscard]] Q_INVOKABLE QString formatKeyEvent(int key, int modifiers) const;
    [[nodiscard]] Q_INVOKABLE QString setBinding(const QString &actionId, const QString &sequence);
    Q_INVOKABLE void resetDefaults();

signals:
    void bindingsChanged();

private:
    void initDefaults();
    void load();
    void save() const;

    QString m_filePath;
    std::vector<HotkeyActionSpec> m_actions;
};

} // namespace smp
