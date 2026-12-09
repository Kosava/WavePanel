#include "windows.h"

#include "desktopentry.h"
#include "platform/platform.h"

#include <QGuiApplication>
#include <QLoggingCategory>
#include <utility>

Q_LOGGING_CATEGORY(lcWindows, "wavepanel.windows")

namespace wp {

WindowBackend *WindowBackend::create(QObject *parent)
{
    const QString name = QGuiApplication::platformName();
#ifdef WAVEPANEL_HAVE_WAYLAND
    if (name.startsWith(QLatin1String("wayland")))
        return platform::wayland::createWindowBackend(parent);
#endif
#ifdef WAVEPANEL_HAVE_X11
    if (name == QLatin1String("xcb"))
        return platform::x11::createWindowBackend(parent);
#endif
    Q_UNUSED(parent);
    return nullptr;
}

WindowModel::WindowModel(QObject *parent) : QAbstractListModel(parent)
{
    qRegisterMetaType<wp::WindowInfo>();
    m_backend = WindowBackend::create(this);
    if (!m_backend)
        return;
    connect(m_backend, &WindowBackend::added, this, [this](const WindowInfo &info) {
        if (rowOf(info.id) >= 0)
            return;
        beginInsertRows({}, count(), count());
        m_windows.append({info, iconForAppId(info.appId), m_nextOrder++});
        endInsertRows();
        emit countChanged();
        qCDebug(lcWindows).noquote() << "+" << info.appId << "|" << info.title;
    });
    connect(m_backend, &WindowBackend::changed, this, [this](const WindowInfo &info) {
        const int row = rowOf(info.id);
        if (row < 0)
            return;
        Entry &e = m_windows[row];
        if (e.info.appId != info.appId)
            e.icon = iconForAppId(info.appId);
        e.info = info;
        emit dataChanged(index(row), index(row));
    });
    connect(m_backend, &WindowBackend::removed, this, [this](quint64 id) {
        const int row = rowOf(id);
        if (row < 0)
            return;
        beginRemoveRows({}, row, row);
        m_windows.removeAt(row);
        endRemoveRows();
        emit countChanged();
    });
    m_backend->start();
    if (!m_backend->available())
        qCWarning(lcWindows).noquote() << tr("The window list is not available (compositor without "
                                             "wlr-foreign-toplevel-management or window manager without EWMH) — "
                                             "the taskbar stays empty");
}

int WindowModel::rowOf(quint64 id) const
{
    for (int i = 0; i < m_windows.size(); ++i)
        if (m_windows[i].info.id == id)
            return i;
    return -1;
}

int WindowModel::rowCount(const QModelIndex &parent) const
{
    return parent.isValid() ? 0 : count();
}

QVariant WindowModel::data(const QModelIndex &index, int role) const
{
    if (!index.isValid() || index.row() >= m_windows.size())
        return {};
    const Entry &e = m_windows[index.row()];
    switch (role) {
    case IdRole: return e.info.id;
    case TitleRole: return e.info.title.isEmpty() ? e.info.appId : e.info.title;
    case AppIdRole: return e.info.appId;
    case IconRole: return e.icon;
    case ActiveRole: return e.info.active;
    case MinimizedRole: return e.info.minimized;
    case MaximizedRole: return e.info.maximized;
    case OutputsRole: return e.info.outputs;
    case OrderRole: return e.order;
    }
    return {};
}

QHash<int, QByteArray> WindowModel::roleNames() const
{
    return {{IdRole, "windowId"}, {TitleRole, "title"}, {AppIdRole, "appId"}, {IconRole, "icon"},
            {ActiveRole, "active"}, {MinimizedRole, "minimized"}, {MaximizedRole, "maximized"},
            {OutputsRole, "outputs"}, {OrderRole, "order"}};
}

void WindowModel::activate(quint64 id)
{
    const int row = rowOf(id);
    if (row < 0 || !m_backend)
        return;
    if (m_windows[row].info.minimized)
        m_backend->setMinimized(id, false);
    m_backend->activate(id);
}

void WindowModel::minimize(quint64 id)
{
    if (rowOf(id) >= 0)
        m_backend->setMinimized(id, true);
}

void WindowModel::close(quint64 id)
{
    if (rowOf(id) >= 0)
        m_backend->close(id);
}

void WindowModel::toggleMaximize(quint64 id)
{
    const int row = rowOf(id);
    if (row >= 0)
        m_backend->setMaximized(id, !m_windows[row].info.maximized);
}

void WindowModel::raiseOrMinimize(quint64 id)
{
    const int row = rowOf(id);
    if (row < 0)
        return;
    const WindowInfo &info = m_windows[row].info;
    if (info.active && !info.minimized)
        m_backend->setMinimized(id, true);
    else
        activate(id);
}

void WindowModel::toggleShowDesktop()
{
    if (!m_backend || m_backend->toggleShowDesktop())
        return;
    // Wayland nema zajedničku komandu za ovo: minimizujemo sve, pa iste te vratimo.
    if (!m_hiddenByShowDesktop.isEmpty()) {
        const QList<quint64> ids = m_hiddenByShowDesktop;
        m_hiddenByShowDesktop.clear();
        for (quint64 id : ids)
            if (rowOf(id) >= 0)
                m_backend->setMinimized(id, false);
        return;
    }
    for (const Entry &e : std::as_const(m_windows)) {
        if (!e.info.minimized) {
            m_hiddenByShowDesktop << e.info.id;
            m_backend->setMinimized(e.info.id, true);
        }
    }
}

// ─── TaskModel ──────────────────────────────────────────────────────────────

TaskModel::TaskModel(QObject *parent) : QSortFilterProxyModel(parent)
{
    setDynamicSortFilter(true);
    connect(this, &QAbstractItemModel::rowsInserted, this, &TaskModel::countChanged);
    connect(this, &QAbstractItemModel::rowsRemoved, this, &TaskModel::countChanged);
    connect(this, &QAbstractItemModel::modelReset, this, &TaskModel::countChanged);
    connect(this, &QAbstractItemModel::layoutChanged, this, &TaskModel::countChanged);
    QSortFilterProxyModel::sort(0);
}

void TaskModel::setSource(QObject *model)
{
    auto *m = qobject_cast<QAbstractItemModel *>(model);
    if (m == sourceModel())
        return;
    setSourceModel(m);
    emit sourceChanged();
    emit countChanged();
}

void TaskModel::setOutput(const QString &output)
{
    if (output == m_output)
        return;
    m_output = output;
    invalidateFilter();
    emit outputChanged();
    emit countChanged();
}

void TaskModel::setSort(const QString &sort)
{
    if (sort == m_sort)
        return;
    m_sort = sort;
    invalidate();
    emit sortChanged();
}

bool TaskModel::filterAcceptsRow(int row, const QModelIndex &parent) const
{
    if (m_output.isEmpty())
        return true;
    const QStringList outputs = sourceModel()->index(row, 0, parent).data(WindowModel::OutputsRole).toStringList();
    // prozor za koji se (još) ne zna ekran ne krijemo
    return outputs.isEmpty() || outputs.contains(m_output);
}

bool TaskModel::lessThan(const QModelIndex &left, const QModelIndex &right) const
{
    const int lo = left.data(WindowModel::OrderRole).toInt(), ro = right.data(WindowModel::OrderRole).toInt();
    int role = 0;
    if (m_sort == QLatin1String("app"))
        role = WindowModel::AppIdRole;
    else if (m_sort == QLatin1String("title"))
        role = WindowModel::TitleRole;
    if (role) {
        const int c = QString::localeAwareCompare(left.data(role).toString().toLower(),
                                                  right.data(role).toString().toLower());
        if (c != 0)
            return c < 0;
    }
    return lo < ro;
}

void TaskModel::cycle(int delta)
{
    const int n = rowCount();
    auto *windows = qobject_cast<WindowModel *>(sourceModel());
    if (n == 0 || !windows)
        return;
    int current = -1;
    for (int i = 0; i < n; ++i)
        if (index(i, 0).data(WindowModel::ActiveRole).toBool())
            current = i;
    const int next = current < 0 ? 0 : ((current + delta) % n + n) % n;
    windows->activate(index(next, 0).data(WindowModel::IdRole).toULongLong());
}

}  // namespace wp
