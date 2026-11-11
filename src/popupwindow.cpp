#include "popupwindow.h"

#include "panelwindow.h"
#include "platform/platform.h"

#include <QKeyEvent>
#include <QMouseEvent>
#include <QLoggingCategory>
#include <QQmlComponent>
#include <QQmlContext>
#include <QQmlEngine>
#include <QQuickItem>
#include <QtMath>
#include <QMetaObject>
#include <QSurfaceFormat>

Q_DECLARE_LOGGING_CATEGORY(lcPanel)

namespace wp {

PopupWindow::PopupWindow(PanelWindow *panel, bool tooltip) : m_panel(panel), m_tooltip(tooltip)
{
    QSurfaceFormat fmt = format();
    fmt.setAlphaBufferSize(8);          // zaobljeni uglovi traže providnost
    setFormat(fmt);
    setColor(Qt::transparent);
    if (tooltip)
        setFlag(Qt::WindowTransparentForInput, true);   // tooltip ne sme da "krade" miša
}

PopupWindow::~PopupWindow()
{
    delete m_content.data();
}

bool PopupWindow::setContent(QQmlComponent *component, const QVariantMap &properties)
{
    delete m_content.data();
    QQmlContext *context = component->creationContext();
    if (!context)
        context = qmlContext(component);
    if (!context)
        context = m_panel->engine()->rootContext();
    QObject *object = component->createWithInitialProperties(properties, context);
    auto *item = qobject_cast<QQuickItem *>(object);
    if (!item) {
        qCWarning(lcPanel).noquote() << "Popup:" << component->errorString();
        delete object;
        return false;
    }
    QQmlEngine::setObjectOwnership(item, QQmlEngine::CppOwnership);
    item->setParentItem(contentItem());
    m_content = item;
    auto resized = [this] {
        if (isVisible())
            place();
    };
    connect(item, &QQuickItem::implicitWidthChanged, this, resized);
    connect(item, &QQuickItem::implicitHeightChanged, this, resized);
    return true;
}

void PopupWindow::openFor(QQuickItem *anchor)
{
    m_owner = anchor;
    place();
}

void PopupWindow::place()
{
    if (!m_content || !m_owner)
        return;
    const QSize size(qMax(1, qCeil(m_content->implicitWidth() > 0 ? m_content->implicitWidth() : m_content->width())),
                     qMax(1, qCeil(m_content->implicitHeight() > 0 ? m_content->implicitHeight()
                                                                  : m_content->height())));
    m_content->setSize(size);

    platform::PopupSpec spec;
    spec.panel = m_panel;
    spec.panelSpec = m_panel->spec();
    spec.anchor = m_owner->mapRectToScene(QRectF(0, 0, m_owner->width(), m_owner->height())).toRect();
    spec.size = size;
    spec.gap = m_tooltip ? 4 : 6;
    spec.keyboard = !m_tooltip;
    spec.centered = m_content->property("popupCentered").toBool();
    m_content->setPosition(platform::showPopup(this, spec));
}

void PopupWindow::close()
{
    if (!isVisible())
        return;
    if (property("wpGrab").toBool()) {
        setMouseGrabEnabled(false);
        setKeyboardGrabEnabled(false);
    }
    hide();
    emit closed();
}

void PopupWindow::mousePressEvent(QMouseEvent *event)
{
    // klik van sadržaja (providni deo na Waylandu, ili bilo gde dok X11 drži miša) zatvara popup
    if (!m_tooltip && m_content) {
        const QRectF rect(m_content->position(), QSizeF(m_content->width(), m_content->height()));
        if (!rect.contains(event->position())) {
            close();
            event->accept();
            return;
        }
    }
    QQuickWindow::mousePressEvent(event);
}

void PopupWindow::exposeEvent(QExposeEvent *event)
{
    QQuickWindow::exposeEvent(event);
    if (isExposed() && property("wpGrab").toBool()) {
        setMouseGrabEnabled(true);
        setKeyboardGrabEnabled(true);
    }
}

void PopupWindow::keyPressEvent(QKeyEvent *event)
{
    // Sadržaj sa funkcijom handleKey(key, text, modifiers) sam obrađuje tastaturu (pretraga u
    // meniju). Tako kucanje radi isto na Waylandu i na X11, gde popup nema pravi fokus.
    if (m_content && m_content->metaObject()->indexOfMethod("handleKey(QVariant,QVariant,QVariant)") >= 0) {
        QVariant handled;
        QMetaObject::invokeMethod(m_content, "handleKey", Q_RETURN_ARG(QVariant, handled),
                                  Q_ARG(QVariant, event->key()), Q_ARG(QVariant, event->text()),
                                  Q_ARG(QVariant, int(event->modifiers())));
        if (handled.toBool()) {
            event->accept();
            return;
        }
    }
    if (event->key() == Qt::Key_Escape) {
        close();
        return;
    }
    QQuickWindow::keyPressEvent(event);
}

}  // namespace wp
