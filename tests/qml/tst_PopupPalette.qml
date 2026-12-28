// SPDX-FileCopyrightText: 2026 UnionTech Software Technology Co., Ltd.
//
// SPDX-License-Identifier: LGPL-3.0-or-later

import QtQuick
import QtQuick.Templates as T
import QtTest
import org.deepin.dtk as D

Item {
    id: root
    width: 320
    height: 240

    Component {
        id: windowComponent
        D.ApplicationWindow {
            width: 320
            height: 240
            visible: true
            D.DWindow.themeType: D.ApplicationHelper.DarkType
        }
    }

    Component {
        id: popupComponent
        D.Popup {
            contentItem: D.Label { text: "App" }
        }
    }

    Component {
        id: toolTipComponent
        D.ToolTip { text: "Hint" }
    }

    TestCase {
        name: "PopupPalette"
        when: windowShown

        function test_windowPalette_data() {
            return [
                { tag: "item", component: popupComponent, type: T.Popup.Item, role: "windowText" },
                { tag: "window", component: popupComponent, type: T.Popup.Window, role: "windowText" },
                { tag: "tooltip", component: toolTipComponent, type: T.Popup.Item, role: "toolTipText" }
            ]
        }

        function test_windowPalette(data) {
            const host = createTemporaryObject(windowComponent, root)
            verify(host)
            const popup = createTemporaryObject(data.component, host.contentItem, { popupType: data.type })
            verify(popup)
            popup.open()
            tryCompare(popup, "opened", true)
            compare(popup.contentItem.color, host.palette[data.role])

            host.D.DWindow.themeType = D.ApplicationHelper.LightType
            tryCompare(popup.contentItem, "color", host.palette[data.role])
            popup.close()
        }
    }
}
