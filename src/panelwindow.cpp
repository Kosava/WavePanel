#include "panelwindow.h"

#include "app.h"
#include "config.h"
#include "i18n.h"
#include "popupwindow.h"

#include <QLoggingCategory>
#include <QQmlComponent>
#include <QQmlEngine>
#include <QQuickItem>
#include <QScreen>
#include <QtMath>
#include <QSurfaceFormat>

Q_LOGGING_CATEGORY(lcPanel, "wavepanel.panel")

namespace wp {

static QVariantList sectionModel(const QStringList &instances, const Config &config, App *app)
{
    QVariantList list;
    for (const QString &instance : instances) {
        const QString name = instance.section(QLatin1Char('#'), 0, 0);
        const QUrl url = app->pluginUrl(name);
        if (!url.isValid()) {
            qCWarning(lcPanel).noquote() << Tr::tr("Plugin %1 does not exist (yet) — skipping it").arg(name);
            continue;
        }
        list << QVariantMap{{QStringLiteral("instance"), instance},
                            {QStringLiteral("name"), name},
                            {QStringLiteral("url"), url},
                            {QStringLiteral("config"), config.pluginConfig(instance)}};
    }
    return list;
}

PanelWindow::PanelWindow(QQmlEngine *engine, App *app, QScreen *screen, const Config &config,
                         const QVariantMap &geometry)
    : QQuickView(engine, nullptr), m_app(app)
{
    m_spec.position = config.panel.value(QStringLiteral("position")).toString();
    m_spec.layer = config.panel.value(QStringLiteral("layer")).toString();
    m_spec.exclusive = config.panel.value(QStringLiteral("exclusive")).toBool();
    m_spec.fullWidth = config.panel.value(QStringLiteral("width")).toString() != QLatin1String("auto");
    m_spec.thickness = geometry.value(QStringLiteral("height"), 40).toInt();
    m_spec.margin = geometry.value(QStringLiteral("margin"), 0).toInt();
    m_spec.marginSide = geometry.value(QStringLiteral("margin_side"), 0).toInt();
    m_spec.screen = screen;
    m_iconSize = geometry.value(QStringLiteral("icon_size"), 22).toInt();
    m_spacing = geometry.value(QStringLiteral("spacing"), 4).toInt();
    m_padding = geometry.value(QStringLiteral("padding"), 6).toInt();

    m_layout = {{QStringLiteral("start"), sectionModel(config.start, config, app)},
                {QStringLiteral("center"), sectionModel(config.center, config, app)},
                {QStringLiteral("end"), sectionModel(config.end, config, app)}};

    QSurfaceFormat fmt = format();
    fmt.setAlphaBufferSize(8);      // plutajuće teme sa zaobljenim uglovima
    setFormat(fmt);
    setColor(Qt::transparent);
    setTitle(QStringLiteral("WavePanel"));

    // Promena rezolucije ili rasporeda monitora: panel se pomeri i ponovo rezerviše ivicu.
    m_screenTimer.setSingleShot(true);
    m_screenTimer.setInterval(200);
    connect(&m_screenTimer, &QTimer::timeout, this, &PanelWindow::screenGeometryChanged);
    if (screen) {
        connect(screen, &QScreen::geometryChanged, &m_screenTimer, qOverload<>(&QTimer::start));
        connect(screen, &QScreen::virtualGeometryChanged, &m_screenTimer, qOverload<>(&QTimer::start));
    }
}

void PanelWindow::screenGeometryChanged()
{
    if (!m_spec.screen || !isVisible())
        return;
    // X11 javlja promenu i kad se samo doda monitor pored; panel se dira samo kad se
    // promene mere njegovog ekrana ili raspored ekrana (od njega zavisi rezervisana ivica).
    const QRect now = m_spec.screen->geometry();
    const QRect all = m_spec.screen->virtualGeometry();
    if (now == m_screenGeometry && all == m_virtualGeometry)
        return;
    const bool resized = now.size() != m_screenGeometry.size();
    m_screenGeometry = now;
    m_virtualGeometry = all;
    closePopup();       // popup je postavljen prema starim merama
    hideTooltip();
    platform::updatePanel(this, m_spec);
    if (resized)
        qCInfo(lcPanel).noquote() << tr("Screen %1 changed size (%2×%3) — panel adjusted")
                                         .arg(screenName()).arg(now.width()).arg(now.height());
}

PanelWindow::~PanelWindow()
{
    // Redosled je bitan. QML sadržaj mora da nestane dok je PanelWindow još ceo: kad bi ga
    // brisao tek QQuickView (posle ovog destruktora), signali koje dugmad šalju pri brisanju
    // stigli bi objektu čiji je naš deo već uništen — to je rušilo panel pri ponovnom učitavanju.
    disconnect(m_tooltipItemGone);
    PopupWindow *popup = m_popup, *tooltip = m_tooltip;
    m_popup = nullptr;
    m_tooltip = nullptr;
    delete popup;       // sadržaj popupa je napravljen u kontekstu plugina, pa ide pre njega
    delete tooltip;
    if (QQuickItem *root = rootObject()) {
        root->disconnect(this);
        delete root;
    }
}

QString PanelWindow::screenName() const
{
    return m_spec.screen ? m_spec.screen->name() : QString();
}

bool PanelWindow::load()
{
    setInitialProperties({{QStringLiteral("panel"), QVariant::fromValue<QObject *>(this)},
                          {QStringLiteral("layout"), m_layout}});
    // full: QML se razvlači na prozor; auto: prozor prati širinu sadržaja
    setResizeMode(m_spec.fullWidth ? QQuickView::SizeRootObjectToView : QQuickView::SizeViewToRootObject);
    setSource(QUrl(QStringLiteral("qrc:/qml/Panel.qml")));
    if (status() != QQuickView::Ready) {
        for (const QQmlError &e : errors())
            qCCritical(lcPanel).noquote() << e.toString();
        return false;
    }
    if (!m_spec.fullWidth) {
        syncSize();
        connect(rootObject(), &QQuickItem::implicitWidthChanged, this, &PanelWindow::syncSize);
        connect(rootObject(), &QQuickItem::implicitHeightChanged, this, &PanelWindow::syncSize);
    }
    platform::setupPanel(this, m_spec);
    if (m_spec.screen) {
        m_screenGeometry = m_spec.screen->geometry();
        m_virtualGeometry = m_spec.screen->virtualGeometry();
    }
    show();
    qCInfo(lcPanel).noquote() << tr("Panel on %1 (%2, %3 px)")
                                     .arg(screenName().isEmpty() ? QStringLiteral("?") : screenName(), m_spec.position)
                                     .arg(m_spec.thickness);
    return true;
}

void PanelWindow::syncSize()
{
    QQuickItem *root = rootObject();
    if (!root)
        return;
    const QSize size = m_spec.vertical()
        ? QSize(m_spec.thickness, qMax(1, qCeil(root->implicitHeight())))
        : QSize(qMax(1, qCeil(root->implicitWidth())), m_spec.thickness);
    if (size == this->size())
        return;
    resize(size);
    if (isVisible())
        platform::updatePanel(this, m_spec);
}

QQuickItem *PanelWindow::popupOwner() const
{
    return m_popup && m_popup->isVisible() ? m_popup->owner() : nullptr;
}

void PanelWindow::showTooltip(QQuickItem *item, const QString &text)
{
    if (!item || text.isEmpty() || popupOwner() == item) {
        hideTooltip();
        return;
    }
    if (!m_tooltip) {
        m_tooltipComponent = new QQmlComponent(engine(), QUrl(QStringLiteral("qrc:/qml/WavePanel/TooltipBubble.qml")), this);
        m_tooltip = new PopupWindow(this, true);
        if (!m_tooltip->setContent(m_tooltipComponent, {})) {
            delete m_tooltip;
            m_tooltip = nullptr;
            return;
        }
    }
    m_tooltip->content()->setProperty("text", text);
    // Dugme može da nestane dok je tooltip otvoren (reload, zatvoren prozor…). Pratimo samo
    // poslednje dugme: veza za prethodno se raskida, pa se veze ne gomilaju. Veza živi koliko
    // i prozor tooltipa, pa ne može da stigne obrisanom objektu.
    if (m_tooltipItem != item) {
        disconnect(m_tooltipItemGone);
        m_tooltipItem = item;
        m_tooltipItemGone = connect(item, &QObject::destroyed, m_tooltip, [tooltip = m_tooltip] { tooltip->hide(); });
    }
    m_tooltip->openFor(item);
}

void PanelWindow::hideTooltip()
{
    if (m_tooltip && m_tooltip->isVisible())
        m_tooltip->hide();
}

bool PanelWindow::togglePopup(QQmlComponent *component, QQuickItem *anchor, const QVariantMap &properties)
{
    hideTooltip();
    const bool sameOwner = popupOwner() == anchor;
    closePopup();
    if (sameOwner || !component || !anchor)
        return false;
    delete m_popup;
    m_popup = new PopupWindow(this, false);
    // Zatvoren popup se briše, da njegov sadržaj ne nastavi da radi u pozadini (tajmeri, merenja).
    connect(m_popup, &PopupWindow::closed, this, [this] {
        if (auto *closed = qobject_cast<PopupWindow *>(sender())) {
            if (closed == m_popup)
                m_popup = nullptr;
            closed->deleteLater();
        }
        emit popupOwnerChanged();
    });
    if (!m_popup->setContent(component, properties)) {
        delete m_popup;
        m_popup = nullptr;
        return false;
    }
    // sadržaj može da zatvori sam sebe: property var popup → popup.close()
    if (m_popup->content()->metaObject()->indexOfProperty("popup") >= 0)
        m_popup->content()->setProperty("popup", QVariant::fromValue<QObject *>(m_popup));
    m_popup->openFor(anchor);
    emit popupOwnerChanged();
    return true;
}

void PanelWindow::closePopup()
{
    if (m_popup && m_popup->isVisible())
        m_popup->close();
}

}  // namespace wp
