// PanelWindow — jedan panel na jednom ekranu. QML ga vidi kao objekat `panel`.
#pragma once

#include "platform/platform.h"

#include <QPointer>
#include <QQmlComponent>
#include <QTimer>
#include <QQuickItem>
#include <QQuickView>
#include <QVariantMap>

class QQmlComponent;
class QQuickItem;

namespace wp {

class App;
struct Config;
class PopupWindow;

class PanelWindow : public QQuickView
{
    Q_OBJECT
    Q_PROPERTY(QString position READ position CONSTANT)
    Q_PROPERTY(bool vertical READ vertical CONSTANT)
    Q_PROPERTY(bool fullWidth READ fullWidth CONSTANT)
    Q_PROPERTY(int thickness READ thickness CONSTANT)
    Q_PROPERTY(int iconSize READ iconSize CONSTANT)
    Q_PROPERTY(int spacing READ spacing CONSTANT)
    Q_PROPERTY(int padding READ padding CONSTANT)
    Q_PROPERTY(QString screenName READ screenName CONSTANT)
    Q_PROPERTY(QQuickItem *popupOwner READ popupOwner NOTIFY popupOwnerChanged)

public:
    PanelWindow(QQmlEngine *engine, App *app, QScreen *screen, const Config &config,
                const QVariantMap &geometry);
    ~PanelWindow() override;

    bool load();
    const platform::PanelSpec &spec() const { return m_spec; }

    QString position() const { return m_spec.position; }
    bool vertical() const { return m_spec.vertical(); }
    bool fullWidth() const { return m_spec.fullWidth; }
    int thickness() const { return m_spec.thickness; }
    int iconSize() const { return m_iconSize; }
    int spacing() const { return m_spacing; }
    int padding() const { return m_padding; }
    QString screenName() const;
    QQuickItem *popupOwner() const;

    // Tooltip uz dugme (na Waylandu ne može da izađe iz prozora panela, pa je zaseban prozor).
    Q_INVOKABLE void showTooltip(QQuickItem *item, const QString &text);
    Q_INVOKABLE void hideTooltip();
    // Popup iz QML komponente uz dugme `anchor`. Ponovni poziv za isto dugme ga zatvara.
    Q_INVOKABLE bool togglePopup(QQmlComponent *component, QQuickItem *anchor,
                                 const QVariantMap &properties = {});
    Q_INVOKABLE void closePopup();

signals:
    void popupOwnerChanged();

private:
    void syncSize();
    void screenGeometryChanged();

    App *m_app;
    platform::PanelSpec m_spec;
    QVariantMap m_layout;       // start/center/end + podešavanja plugina, za QML
    int m_iconSize = 22, m_spacing = 4, m_padding = 6;
    PopupWindow *m_tooltip = nullptr;
    PopupWindow *m_popup = nullptr;
    QQmlComponent *m_tooltipComponent = nullptr;
    QPointer<QQuickItem> m_tooltipItem;             // dugme čiji je tooltip prikazan
    QMetaObject::Connection m_tooltipItemGone;      // to dugme nestaje → sakrij tooltip
    QTimer m_screenTimer;                           // promena rezolucije stiže u više koraka
    QRect m_screenGeometry, m_virtualGeometry;      // mere ekrana za koje je panel postavljen
};

}  // namespace wp
