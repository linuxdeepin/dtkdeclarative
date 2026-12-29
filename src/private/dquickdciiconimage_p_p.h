// SPDX-FileCopyrightText: 2022 - 2026 UnionTech Software Technology Co., Ltd.
//
// SPDX-License-Identifier: LGPL-3.0-or-later

#ifndef DQUICKDCIICONIMAGE_P_P_H
#define DQUICKDCIICONIMAGE_P_P_H

#include "dquickiconimage_p.h"
#include "dqmlglobalobject_p.h"
#include "dquickdciiconimage_p.h"
#include "dquickiconimage_p_p.h"

#include <dobject_p.h>
#include <DDciIconPalette>
#include <DDciIconPlayer>
#include <QTimer>

DQUICK_BEGIN_NAMESPACE
struct SharedDciIcon;
class DQuickDciIconImageItemPrivate : public DQuickIconImagePrivate
{
    Q_DECLARE_PUBLIC(DQuickIconImage)

public:
    DQuickDciIconImageItemPrivate(DQuickDciIconImagePrivate *pqq);
#if QT_VERSION >= QT_VERSION_CHECK(6, 0, 0)
    bool transformChanged(QQuickItem *transformedItem) override;
#endif
    void maybeUpdateUrl();
    void play(int mode);
    QUrlQuery getUrlQuery();

    void updatePlayer(const QString &iconPath);
    void updatePlayerIconSize();
private:
    DQuickDciIconImagePrivate *parentPriv;
    DDciIconPlayer *player = nullptr;
    QSharedPointer<SharedDciIcon> sharedIcon;
};

class DQuickDciIconImagePrivate : public DCORE_NAMESPACE::DObjectPrivate
{
    Q_DECLARE_PUBLIC(DQuickDciIconImage)

public:
    DQuickDciIconImagePrivate(DQuickDciIconImage *qq);
    void layout();
    void scheduleLayout();
    void updateImageSourceUrl();
    void play(DQMLGlobalObject::ControlState mode);

    DDciIconPalette palette;
    DQuickIconImage *imageItem;
    QTimer *layoutTimer = nullptr;
    DQMLGlobalObject::ControlState mode = DQMLGlobalObject::NormalState;
    DGuiApplicationHelper::ColorType theme = DGuiApplicationHelper::ColorType::LightType;
    bool fallbackToQIcon = true;
};

DQUICK_END_NAMESPACE
#endif // DQUICKDCIICONIMAGE_P_P_H
