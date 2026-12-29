// SPDX-FileCopyrightText: 2022 - 2026 UnionTech Software Technology Co., Ltd.
//
// SPDX-License-Identifier: LGPL-3.0-or-later

import QtQuick
import QtQuick.Window
import QtQuick.Templates as T
import org.deepin.dtk 1.0 as D
import org.deepin.dtk.style 1.0 as DS

T.Popup {
    id: control
    popupType: T.Popup.Window

    palette: parent && parent.Window.window ? parent.Window.window.palette : D.DTK.palette
    focus: popupType === Popup.Window
    D.PopupHandle.enabled: popupType === Popup.Window

    property bool closeOnInactive: true
    readonly property bool active: parent && parent.Window.active

    implicitWidth: DS.Style.control.implicitWidth(control)
    implicitHeight: DS.Style.control.implicitHeight(control)

    padding: DS.Style.popup.padding

    background: Loader {
        sourceComponent: control.popupType === Popup.Window
                         ? windowBlurComponent : floatingPanelComponent

        Component {
            id: windowBlurComponent
            D.StyledBehindWindowBlur {
                implicitWidth: DS.Style.popup.width
                implicitHeight: DS.Style.popup.height
            }
        }

        Component {
            id: floatingPanelComponent
            FloatingPanel {
                implicitHeight: DS.Style.popup.height
                implicitWidth: DS.Style.popup.width
                radius: DS.Style.popup.radius
            }
        }
    }

    onActiveChanged: {
        if (!active && closeOnInactive) {
            control.close()
        }
    }
}
