// SPDX-FileCopyrightText: 2021 - 2026 UnionTech Software Technology Co., Ltd.
//
// SPDX-License-Identifier: LGPL-3.0-or-later

#include "dquickdciiconimage_p_p.h"

#include <DIconTheme>
#include <DGuiApplicationHelper>
#include <DPlatformTheme>

#include <QDateTime>
#include <QFileInfo>
#include <QGlobalStatic>
#include <QUrlQuery>
#include <QQuickWindow>
#include <QPoint>

DQUICK_BEGIN_NAMESPACE
DGUI_USE_NAMESPACE

static QString appIconThemeName()
{
    return DGuiApplicationHelper::instance()->applicationTheme()->iconThemeName();
}

static QString findDciIconPath(const QString &iconName, const QString &themeName)
{
    QString iconPath;
    auto cached = DIconTheme::cached();

    if (cached) {
        iconPath = cached->findDciIconFile(iconName, themeName);
    } else {
        iconPath = DIconTheme::findDciIconFile(iconName, themeName);
    }
    return iconPath;
}

// Quick items share parsed data on the GUI thread, never playback state.
struct SharedDciIcon
{
    explicit SharedDciIcon(const QFileInfo &file)
        : path(file.filePath()), modified(file.lastModified()), size(file.size()), icon(path)
    {
    }

    QString path;
    QDateTime modified;
    qint64 size;
    DDciIcon icon;
};

using DciIconCache = QHash<QString, QWeakPointer<SharedDciIcon>>;
Q_GLOBAL_STATIC(DciIconCache, dciIconCache)

static QSharedPointer<SharedDciIcon> loadDciIcon(const QString &path)
{
    const QFileInfo file(path);
    auto shared = dciIconCache->value(path).toStrongRef();
    if (shared && shared->modified == file.lastModified() && shared->size == file.size())
        return shared;

    shared.reset(new SharedDciIcon(file), [](SharedDciIcon *data) {
        // A replacement for the same path may already be in use.
        if (dciIconCache.exists() && dciIconCache->value(data->path).isNull())
            dciIconCache->remove(data->path);
        delete data;
    });
    if (shared->icon.isNull())
        return {};
    dciIconCache->insert(path, shared);
    return shared;
}

static DDciIcon::Mode controlState2DciMode(int state)
{
    DDciIcon::Mode dcimode = DDciIcon::Normal;
    switch (state) {
    case DQMLGlobalObject::NormalState:
        dcimode = DDciIcon::Normal;
        break;
    case DQMLGlobalObject::DisabledState:
        dcimode = DDciIcon::Disabled;
        break;
    case DQMLGlobalObject::HoveredState:
        dcimode = DDciIcon::Hover;
        break;
    case DQMLGlobalObject::PressedState:
        dcimode = DDciIcon::Pressed;
        break;
    default:
        break;
    }

    return dcimode;
}

static inline DDciIcon::Theme dciTheme(DGuiApplicationHelper::ColorType type)
{
    return type == DGuiApplicationHelper::DarkType ? DDciIcon::Dark : DDciIcon::Light;
}

DQuickDciIconImageItemPrivate::DQuickDciIconImageItemPrivate(DQuickDciIconImagePrivate *pqq)
    : parentPriv(pqq)
{

}

#if QT_VERSION >= QT_VERSION_CHECK(6, 0, 0)
bool DQuickDciIconImageItemPrivate::transformChanged(QQuickItem *transformedItem)
{
    const bool observesTransform = DQuickIconImagePrivate::transformChanged(transformedItem);
    if (transformedItem != q_func())
        parentPriv->scheduleLayout();
    return observesTransform;
}
#endif

void DQuickDciIconImageItemPrivate::maybeUpdateUrl()
{
    Q_Q(DQuickIconImage);
    if (parentPriv->imageItem->name().isEmpty() || iconType != ThemeIconName) {
        return DQuickIconImagePrivate::maybeUpdateUrl();
    }

    if (!DQMLGlobalObject::hasAnimation()) {
        QUrl url;
        url.setScheme(QLatin1String("image"));
        url.setHost(QLatin1String("dtk.dci.icon"));
        url.setQuery(getUrlQuery());
        q->setSource(url);
        return;
    }

    QString iconPath = findDciIconPath(parentPriv->imageItem->name(), appIconThemeName());
    if (iconPath.isEmpty())
        return DQuickIconImagePrivate::maybeUpdateUrl();

    updatePlayer(iconPath);

    if (player)
        player->setMode(controlState2DciMode(parentPriv->mode));
}

void DQuickDciIconImageItemPrivate::play(int mode)
{
    Q_Q(DQuickIconImage);
    if (parentPriv->imageItem->name().isEmpty() || iconType != ThemeIconName) {
        return;
    }

    updatePlayer(findDciIconPath(parentPriv->imageItem->name(), appIconThemeName()));

    if (player)
        player->play(controlState2DciMode(mode));
}

QUrlQuery DQuickDciIconImageItemPrivate::getUrlQuery()
{
    QUrlQuery query;
    query.addQueryItem(QLatin1String("name"), parentPriv->imageItem->name());
    query.addQueryItem(QLatin1String("mode"), QString::number(parentPriv->mode));
    query.addQueryItem(QLatin1String("theme"), QString::number(parentPriv->theme));
    query.addQueryItem(QLatin1String("themeName"), QIcon::themeName());
    DDciIconPalette pal = parentPriv->palette;
    if (!parentPriv->palette.foreground().isValid() && q_func()->color().isValid()) {
        pal.setForeground(q_func()->color());
    }
    query.addQueryItem(QLatin1String("palette"), DDciIconPalette::convertToString(pal));
    query.addQueryItem(QLatin1String("devicePixelRatio"), QString::number(devicePixelRatio));
    query.addQueryItem(QLatin1String("fallbackToQIcon"), QString::number(parentPriv->fallbackToQIcon));

    return query;
}

void DQuickDciIconImageItemPrivate::updatePlayerIconSize()
{
    if (!player)
        return;

    int boundingSize = qMax(q_func()->sourceSize().width(), q_func()->sourceSize().height());

    player->setIconSize(boundingSize);
}

void DQuickDciIconImageItemPrivate::updatePlayer(const QString &iconPath)
{
    if (iconPath.isEmpty())
        return;

    const bool iconChanged = !sharedIcon || sharedIcon->path != iconPath;
    if (iconChanged) {
        auto icon = loadDciIcon(iconPath);
        if (!icon)
            return;
        sharedIcon = icon;
    }

    if (!player) {
        Q_Q(DQuickIconImage);
        player = new DDciIconPlayer(parentPriv->imageItem);
        QObject::connect(player, &DDciIconPlayer::updated, parentPriv->imageItem, [this](){
            parentPriv->imageItem->setImage(player->currentImage());
        });
        QObject::connect(parentPriv->imageItem, &DQuickIconImage::sourceSizeChanged, player, [this](){
            updatePlayerIconSize();
        });

        // 只在初始化和 sourceSizeChanged 时更新图标大小
        // 防止出现 dpr > 1.0 时未设置 sourceSize 的 item 在 updatePlayer 时图标一直放大
        updatePlayerIconSize();
    }

    if (iconChanged)
        player->setIcon(sharedIcon->icon);

    player->setTheme(dciTheme(parentPriv->theme));

    DDciIconPalette palette = parentPriv->palette;
    if (!parentPriv->palette.foreground().isValid() && q_func()->color().isValid())
        palette.setForeground(q_func()->color());

    player->setPalette(palette);

    // treeland下拿qApp的缩放不准确，初始化的时候尝试去更新一次缩放
    refreshDtkDevicePixelRatio();

    player->setDevicePixelRatio(devicePixelRatio);
}

DQuickDciIconImagePrivate::DQuickDciIconImagePrivate(DQuickDciIconImage *qq)
    : DObjectPrivate(qq)
    , imageItem(new DQuickIconImage(*new DQuickDciIconImageItemPrivate(this), qq))
{
    QObject::connect(imageItem, &DQuickIconImage::nameChanged, qq, &DQuickDciIconImage::nameChanged);
    QObject::connect(imageItem, &DQuickIconImage::asynchronousChanged, qq, &DQuickDciIconImage::asynchronousChanged);
    QObject::connect(imageItem, &DQuickIconImage::cacheChanged, qq, &DQuickDciIconImage::cacheChanged);
    QObject::connect(imageItem, &DQuickIconImage::fillModeChanged, qq, &DQuickDciIconImage::fillModeChanged);
#if QT_VERSION >= QT_VERSION_CHECK(6, 8, 0)
    QObject::connect(imageItem, &DQuickIconImage::retainWhileLoadingChanged, qq, &DQuickDciIconImage::retainWhileLoadingChanged);
#endif
}

void DQuickDciIconImagePrivate::layout()
{
    Q_Q(DQuickDciIconImage);
    if (!q->isComponentComplete())
        return;

    qreal targetX = (q->width() - imageItem->width()) / 2.0;
    qreal targetY = (q->height() - imageItem->height()) / 2.0;

    if (!q->parentItem() || !q->window()) {
        imageItem->setPosition(QPointF(targetX, targetY));
        return;
    }

    QPointF scenePos = q->mapToScene(QPointF(targetX, targetY));
    
    qreal dpr = q->window()->effectiveDevicePixelRatio();

    qreal physicalX = qRound(scenePos.x() * dpr);
    qreal physicalY = qRound(scenePos.y() * dpr);

    QPointF localPos = q->mapFromScene(QPointF(physicalX / dpr, physicalY / dpr));

    imageItem->setPosition(localPos);
}

void DQuickDciIconImagePrivate::scheduleLayout()
{
    Q_Q(DQuickDciIconImage);
#if QT_VERSION >= QT_VERSION_CHECK(6, 0, 0)
    q->polish();
#else
    if (!layoutTimer) {
        layoutTimer = new QTimer(q);
        layoutTimer->setSingleShot(true);
        layoutTimer->setInterval(50);
        QObject::connect(layoutTimer, &QTimer::timeout, q, [this]() {
            layout();
        });
    }
    layoutTimer->start();
#endif
}

void DQuickDciIconImagePrivate::updateImageSourceUrl()
{
    imageItem->d_func()->maybeUpdateUrl();
}

void DQuickDciIconImagePrivate::play(DQMLGlobalObject::ControlState mode)
{
    imageItem->d_func()->play(mode);
}

DQuickDciIconImage::DQuickDciIconImage(QQuickItem *parent)
    : QQuickItem(parent)
    , DObject(*new DQuickDciIconImagePrivate(this))
{
    D_D(DQuickDciIconImage);
#if QT_VERSION >= QT_VERSION_CHECK(6, 0, 0)
    d->imageItem->setFlag(QQuickItem::ItemObservesViewport);
#endif
    connect(d->imageItem, &QQuickImage::implicitWidthChanged, this, [this, d]() { setImplicitWidth(d->imageItem->implicitWidth()); });
    connect(d->imageItem, &QQuickImage::implicitHeightChanged, this, [this, d]() { setImplicitHeight(d->imageItem->implicitHeight()); });
    connect(this, &DQuickDciIconImage::smoothChanged, d->imageItem, &QQuickImage::setSmooth);
    connect(d->imageItem, &QQuickItem::widthChanged, this, [d]() { d->scheduleLayout(); });
    connect(d->imageItem, &QQuickItem::heightChanged, this, [d]() { d->scheduleLayout(); });
}

DQuickDciIconImage::~DQuickDciIconImage()
{
    D_D(DQuickDciIconImage);
    if (d->imageItem) {
        d->imageItem->disconnect(this);
    }
    if (d->layoutTimer) {
        d->layoutTimer->stop();
        delete d->layoutTimer;
        d->layoutTimer = nullptr;
    }
}

QString DQuickDciIconImage::name() const
{
    D_DC(DQuickDciIconImage);
    return d->imageItem->name();
}

void DQuickDciIconImage::setName(const QString &name)
{
    D_D(DQuickDciIconImage);
    d->imageItem->setName(name);
}

DQMLGlobalObject::ControlState DQuickDciIconImage::mode() const
{
    D_DC(DQuickDciIconImage);
    return d->mode;
}

void DQuickDciIconImage::setMode(DQMLGlobalObject::ControlState mode)
{
    D_D(DQuickDciIconImage);
    if (d->mode == mode)
        return;

    d->mode = mode;
    d->updateImageSourceUrl();
    Q_EMIT modeChanged();
}

void DQuickDciIconImage::play(DQMLGlobalObject::ControlState mode)
{
    D_D(DQuickDciIconImage);
    if (d->imageItem)
        d->play(mode);
}

DGuiApplicationHelper::ColorType DQuickDciIconImage::theme() const
{
    D_DC(DQuickDciIconImage);
    return d->theme;
}

void DQuickDciIconImage::setTheme(DGuiApplicationHelper::ColorType theme)
{
    D_D(DQuickDciIconImage);
    if (d->theme == theme)
        return;

    d->theme = theme;
    d->updateImageSourceUrl();
    Q_EMIT themeChanged();
}

DDciIconPalette DQuickDciIconImage::palette() const
{
    D_DC(DQuickDciIconImage);
    return d->palette;
}

void DQuickDciIconImage::setPalette(const DDciIconPalette &palette)
{
    D_D(DQuickDciIconImage);
    if (d->palette == palette)
        return;

    d->palette = palette;
    d->updateImageSourceUrl();
    Q_EMIT paletteChanged();
}

QSize DQuickDciIconImage::sourceSize() const
{
    D_DC(DQuickDciIconImage);
    return d->imageItem->sourceSize();
}

void DQuickDciIconImage::setSourceSize(const QSize &size)
{
    D_D(DQuickDciIconImage);
    d->imageItem->setSourceSize(size);
    d->updateImageSourceUrl();
    Q_EMIT sourceSizeChanged();
}

void DQuickDciIconImage::setMirror(bool mirror)
{
    D_D(DQuickDciIconImage);
    d->imageItem->setMirror(mirror);
}

bool DQuickDciIconImage::mirror() const
{
    D_DC(DQuickDciIconImage);
    return d->imageItem->mirror();
}

bool DQuickDciIconImage::fallbackToQIcon() const
{
    D_DC(DQuickDciIconImage);
    return d->fallbackToQIcon;
}

void DQuickDciIconImage::setFallbackToQIcon(bool newFallbackToQIcon)
{
    D_D(DQuickDciIconImage);
    if (d->fallbackToQIcon == newFallbackToQIcon)
        return;
    d->fallbackToQIcon = newFallbackToQIcon;
    Q_EMIT fallbackToQIconChanged();
    d->updateImageSourceUrl();
}

bool DQuickDciIconImage::asynchronous() const
{
    D_DC(DQuickDciIconImage);
    return d->imageItem->asynchronous();
}

void DQuickDciIconImage::setAsynchronous(bool async)
{
    D_D(DQuickDciIconImage);
    d->imageItem->setAsynchronous(async);
}

#if QT_VERSION >= QT_VERSION_CHECK(6, 8, 0)
bool DQuickDciIconImage::retainWhileLoading() const
{
    D_DC(DQuickDciIconImage);
    return d->imageItem->retainWhileLoading();
}

void DQuickDciIconImage::setRetainWhileLoading(bool retain)
{
    D_D(DQuickDciIconImage);
    d->imageItem->setRetainWhileLoading(retain);
}
#endif

void DQuickDciIconImage::setFillMode(QQuickImage::FillMode mode)
{
    D_D(DQuickDciIconImage);
    d->imageItem->setFillMode(mode);
}

QQuickImage::FillMode DQuickDciIconImage::fillMode() const
{
    D_DC(DQuickDciIconImage);
    return d->imageItem->fillMode();
}

bool DQuickDciIconImage::cache() const
{
    D_DC(DQuickDciIconImage);
    return d->imageItem->cache();
}

void DQuickDciIconImage::setCache(bool cache)
{
    D_D(DQuickDciIconImage);
    d->imageItem->setCache(cache);
}

Dtk::Quick::DQuickIconImage *DQuickDciIconImage::imageItem() const
{
    D_DC(DQuickDciIconImage);
    return d->imageItem;
}

bool DQuickDciIconImage::isNull(const QString &iconName)
{
    return findDciIconPath(iconName,  appIconThemeName()).isEmpty();
}

DQuickIconAttached *DQuickDciIconImage::qmlAttachedProperties(QObject *object)
{
    auto item = qobject_cast<QQuickItem *>(object);

    if (!item)
        return nullptr;

    return new DQuickIconAttached(item);
}

#if QT_VERSION >= QT_VERSION_CHECK(6, 0, 0)
void DQuickDciIconImage::updatePolish()
{
    D_D(DQuickDciIconImage);
    d->layout();
}
#endif

void DQuickDciIconImage::classBegin()
{
    D_D(DQuickDciIconImage);
    QQmlEngine::setContextForObject(d->imageItem, QQmlEngine::contextForObject(this));
    QQuickItem::classBegin();
}

void DQuickDciIconImage::componentComplete()
{
    D_D(DQuickDciIconImage);
    d->imageItem->componentComplete();
    QQuickItem::componentComplete();
    d->layout();
}

#if QT_VERSION < QT_VERSION_CHECK(6, 0, 0)
void DQuickDciIconImage::geometryChanged(const QRectF &newGeometry, const QRectF &oldGeometry)
{
    QQuickItem::geometryChanged(newGeometry, oldGeometry);
    d_func()->scheduleLayout();
}
#else
void DQuickDciIconImage::geometryChange(const QRectF &newGeometry, const QRectF &oldGeometry)
{
    QQuickItem::geometryChange(newGeometry, oldGeometry);
    d_func()->scheduleLayout();
}
#endif

void DQuickDciIconImage::itemChange(ItemChange change, const ItemChangeData &value)
{
    QQuickItem::itemChange(change, value);

    if ((change == ItemParentHasChanged && parentItem()) 
        || change == ItemDevicePixelRatioHasChanged 
        || change == ItemSceneChange) {
        d_func()->scheduleLayout();
    }
}

class DQuickIconAttachedPrivate : public DCORE_NAMESPACE::DObjectPrivate
{
    D_DECLARE_PUBLIC(DQuickIconAttached)
public:
    DQuickIconAttachedPrivate(DCORE_NAMESPACE::DObject *qq)
    : DObjectPrivate(qq)
    {}

    DQMLGlobalObject::ControlState mode = DQMLGlobalObject::NormalState;
    DGuiApplicationHelper::ColorType theme = DGuiApplicationHelper::ColorType::LightType;
    DDciIconPalette palette;
    bool fallbackToQIcon = true;
};

DQuickIconAttached::DQuickIconAttached(QQuickItem *parent)
    : QObject(parent)
    , DObject(*new DQuickIconAttachedPrivate(this))
{
}

DQuickIconAttached::~DQuickIconAttached()
{
}

DQMLGlobalObject::ControlState DQuickIconAttached::mode() const
{
    D_DC(DQuickIconAttached);
    return d->mode;
}

void DQuickIconAttached::setMode(DQMLGlobalObject::ControlState mode)
{
    D_D(DQuickIconAttached);
    if (d->mode == mode)
        return;

    d->mode = mode;
    Q_EMIT modeChanged();
}

DGuiApplicationHelper::ColorType DQuickIconAttached::theme() const
{
    D_DC(DQuickIconAttached);
    return d->theme;
}

void DQuickIconAttached::setTheme(DGuiApplicationHelper::ColorType theme)
{
    D_D(DQuickIconAttached);
    if (d->theme == theme)
        return;

    d->theme = theme;
    Q_EMIT themeChanged();
}

DDciIconPalette DQuickIconAttached::palette() const
{
    D_DC(DQuickIconAttached);
    return d->palette;
}

void DQuickIconAttached::setPalette(const DDciIconPalette &palette)
{
    D_D(DQuickIconAttached);
    if (d->palette == palette)
        return;

    d->palette = palette;
    Q_EMIT paletteChanged();
}

bool DQuickIconAttached::fallbackToQIcon() const
{
    D_DC(DQuickIconAttached);
    return d->fallbackToQIcon;
}

void DQuickIconAttached::setFallbackToQIcon(bool newFallbackToQIcon)
{
    D_D(DQuickIconAttached);
    if (d->fallbackToQIcon == newFallbackToQIcon)
        return;
    d->fallbackToQIcon = newFallbackToQIcon;
    Q_EMIT fallbackToQIconChanged();
}

DQUICK_END_NAMESPACE
