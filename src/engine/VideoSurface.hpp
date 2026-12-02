#pragma once

#include "engine/MpvController.hpp"

#include <QPointer>
#include <QQuickFramebufferObject>

namespace smp {

/**
 * Qt Quick scene-graph item that renders libmpv frames directly into an OpenGL FBO.
 */
class VideoSurface : public QQuickFramebufferObject {
    Q_OBJECT
    Q_PROPERTY(smp::MpvController *controller READ controller WRITE setController NOTIFY controllerChanged)

public:
    explicit VideoSurface(QQuickItem *parent = nullptr);
    ~VideoSurface() override = default;

    [[nodiscard]] MpvController *controller() const noexcept { return m_controller.data(); }
    void setController(MpvController *controller);

    [[nodiscard]] Renderer *createRenderer() const override;

    Q_INVOKABLE void requestUpdate();

signals:
    void controllerChanged();

private:
    QPointer<MpvController> m_controller;
};

} // namespace smp
