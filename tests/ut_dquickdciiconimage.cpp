// SPDX-FileCopyrightText: 2023-2026 UnionTech Software Technology Co., Ltd.
//
// SPDX-License-Identifier: LGPL-3.0-or-later

#include <gtest/gtest.h>

#include "test_helper.hpp"
#include "dquickdciiconimage_p_p.h"

#include <QQuickItem>
#include <QTemporaryDir>

DQUICK_USE_NAMESPACE

TEST(ut_DQuickDciIconImage, properties)
{
    ControlHelper<> helper("qrc:/qml/DciIcon.qml");
    ASSERT_TRUE(helper.object);

    DQuickDciIconImage *target = helper.object->findChild<DQuickDciIconImage *>();
    EXPECT_EQ(target->name(), "switch_button");
    EXPECT_EQ(target->mode(), DTK_QUICK_NAMESPACE::DQMLGlobalObject::NormalState);
    EXPECT_EQ(target->theme(), DGuiApplicationHelper::LightType);
    EXPECT_EQ(target->sourceSize(), QSize(0, 0));
    EXPECT_EQ(target->mirror(), false);
    EXPECT_EQ(target->fallbackToQIcon(), true);
    QTest::qWait(1); // TODO: Resolve crash
    EXPECT_EQ(target->isNull("switch_button"), false);
}

TEST(ut_DQuickDciIconImage, image)
{
    QuickViewHelper<> helper("qrc:/qml/DciIcon.qml");
    ASSERT_TRUE(helper.object);

    auto windowImange = helper.object->window()->grabWindow();
    EXPECT_EQ(windowImange.pixelColor(QPoint(50, 50)), QColor(16, 131, 245)); // NOTICE: color ?
}

TEST(ut_DQuickDciIconImage, shareParsedIconWhileInUse)
{
    QTemporaryDir dir;
    const auto path = dir.filePath("icon.dci");
    ASSERT_TRUE(QFile::copy(":/dsg/built-in-icons/switch_button.dci", path));

    DQuickDciIconImage first;
    DQuickDciIconImage second;
    auto item = [](DQuickDciIconImage &image) {
        return static_cast<DQuickDciIconImageItemPrivate *>(image.imageItem()->d_func());
    };
    auto a = item(first);
    auto b = item(second);
    a->updatePlayer(path);
    b->updatePlayer(path);
    ASSERT_TRUE(a->sharedIcon);
    EXPECT_EQ(a->sharedIcon, b->sharedIcon);
    EXPECT_NE(a->player, b->player);
    auto original = a->sharedIcon.toWeakRef();

    ASSERT_TRUE(QFile::remove(path));
    ASSERT_TRUE(QFile::copy(":/dsg/built-in-icons/switch_on.dci", path));
    DQuickDciIconImage replacement;
    auto c = item(replacement);
    c->updatePlayer(path);
    ASSERT_TRUE(c->sharedIcon);
    EXPECT_NE(a->sharedIcon, c->sharedIcon);

    a->updatePlayer(":/dsg/built-in-icons/switch_on.dci");
    EXPECT_FALSE(original.isNull());
    b->updatePlayer(":/dsg/built-in-icons/switch_on.dci");
    EXPECT_TRUE(original.isNull());
    a->updatePlayer(path);
    EXPECT_EQ(a->sharedIcon, c->sharedIcon);
}
