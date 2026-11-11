// PopupWindow — zaseban prozor uz panel: tooltip, kalendar, kasnije meni i tray meniji.
#pragma once

#include <QPointer>
#include <QQmlComponent>
#include <QQuickItem>
#include <QQuickWindow>
#include <QVariantMap>

class QQmlComponent;
class QQuickItem;

namespace wp {

class PanelWindow;

class PopupWindow : public QQuickWindow
{
    Q_OBJECT
public:
    PopupWindow(PanelWindow *panel, bool tooltip);
    ~PopupWindow() override;

    // Napravi sadržaj iz QML komponente; veličina prozora prati implicitnu veličinu sadržaja.
    bool setContent(QQmlComponent *component, const QVariantMap &properties);
    QQuickItem *content() const { return m_content; }
    QQuickItem *owner() const { return m_owner; }

    void openFor(QQuickItem *anchor);
    Q_INVOKABLE void close();

signals:
    void closed();

protected:
    void keyPressEvent(QKeyEvent *event) override;
    void mousePressEvent(QMouseEvent *event) override;
    void exposeEvent(QExposeEvent *event) override;

private:
    void place();

    PanelWindow *m_panel;
    bool m_tooltip;
    QPointer<QQuickItem> m_content;
    QPointer<QQuickItem> m_owner;
};

}  // namespace wp
