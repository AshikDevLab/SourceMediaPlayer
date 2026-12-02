#pragma once

#include <QObject>
#include <QString>
#include <QWindow>

namespace smp {

/**
 * Cross-platform window integration helper.
 * Applies native Always-on-Top hints without forcing Qt to recreate
 * the OpenGL window or tear down mpv_render_context.
 */
class WindowController : public QObject {
    Q_OBJECT

    Q_PROPERTY(bool nativeAlwaysOnTopSupported READ nativeAlwaysOnTopSupported CONSTANT)
    Q_PROPERTY(QString platformName READ platformName CONSTANT)

public:
    explicit WindowController(QObject *parent = nullptr);
    ~WindowController() override = default;

    [[nodiscard]] bool nativeAlwaysOnTopSupported() const;
    [[nodiscard]] QString platformName() const;

    Q_INVOKABLE bool setAlwaysOnTop(QWindow *window, bool enabled);
};

} // namespace smp
