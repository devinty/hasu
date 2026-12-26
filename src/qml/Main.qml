import QtQuick
import QtQuick.Controls
import QtQuick.Layouts
import QtQuick.Dialogs
import Hasu.Motion 1.0
import "Design.js" as Design
import "components"

ApplicationWindow {
    id: window
    width: 1360
    height: 860
    minimumWidth: 1024
    minimumHeight: 680
    visible: true
    title: qsTr("Hasu")
    color: Theme.canvas
    objectName: "window"

    readonly property string screen: stack.currentItem && stack.currentItem.screenName
                                     ? stack.currentItem.screenName : ""
    readonly property bool immersive: screen === "exam" || screen === "onboarding"
    property string selectedTab: "dashboard"

    Component.onCompleted: {
        stack.push(screenUrl(app.firstRun ? "onboarding" : "dashboard"), { nav: window })
        if (workspace.upgradeWarningRequired)
            workspaceUpgradeWarning.open()
    }

    Binding { target: Theme; property: "dark"; value: settings.dark }
    Binding { target: Theme; property: "reducedMotion"; value: settings.reducedMotion }

    Backdrop { anchors.fill: parent }

    StackView {
        id: stack
        objectName: "stack"
        anchors.fill: parent
        // The initial screen is pushed once the window is complete so the
        // StackView owns a single, fully constructed root item.

        pushEnter: Transition {
            ParallelAnimation {
                NumberAnimation {
                    property: "opacity"; from: 0; to: 1
                    duration: Theme.reducedMotion ? 0 : 260
                    easing.type: Easing.OutCubic
                }
                NumberAnimation {
                    property: "y"; from: 18; to: 0
                    duration: Theme.reducedMotion ? 0 : 380
                    easing.type: Easing.OutCubic
                }
            }
        }
        pushExit: Transition {
            NumberAnimation {
                property: "opacity"; to: 0
                duration: Theme.reducedMotion ? 0 : 180
                easing.type: Easing.InCubic
            }
        }
        popEnter: Transition {
            ParallelAnimation {
                NumberAnimation {
                    property: "opacity"; from: 0; to: 1
                    duration: Theme.reducedMotion ? 0 : 240
                }
                NumberAnimation {
                    property: "y"; from: -12; to: 0
                    duration: Theme.reducedMotion ? 0 : 320
                    easing.type: Easing.OutCubic
                }
            }
        }
        popExit: Transition {
            NumberAnimation {
                property: "opacity"; to: 0
                duration: Theme.reducedMotion ? 0 : 160
            }
        }
        replaceEnter: Transition {
            NumberAnimation {
                property: "opacity"; from: 0; to: 1
                duration: Theme.reducedMotion ? 0 : 280
                easing.type: Easing.OutCubic
            }
        }
        replaceExit: Transition {
            NumberAnimation {
                property: "opacity"; to: 0
                duration: Theme.reducedMotion ? 0 : 160
            }
        }
    }

    NavIsland {
        id: island
        anchors.horizontalCenter: parent.horizontalCenter
        anchors.bottom: parent.bottom
        anchors.bottomMargin: 24
        current: window.selectedTab
        visible: !window.immersive && !app.firstRun
        opacity: visible ? 1 : 0
        Behavior on opacity { NumberAnimation { duration: Theme.reducedMotion ? 0 : 180 } }
        onNavigate: function (name) { window.tab(name) }
    }

    Toast {
        id: toast
        anchors.horizontalCenter: parent.horizontalCenter
        anchors.bottom: parent.bottom
        anchors.bottomMargin: 104
        z: 70
    }

    ModalDialog {
        id: workspaceUpgradeWarning
        objectName: "workspaceUpgradeWarning"
        modal: true
        title: qsTr("Back up this workspace before opening")
        standardButtons: Dialog.NoButton
        width: Math.min(560, window.width - 48)
        onVisibleChanged: {
            if (visible)
                backupAcknowledged.checked = false
        }

        ColumnLayout {
            width: parent.width
            spacing: 14

            Text {
                Layout.fillWidth: true
                text: qsTr("The selected folder already contains a Hasu workspace. This Kernel may upgrade schemas 1–3 to schema 4 when it opens. Older Hasu versions cannot reopen a schema-4 workspace.")
                color: Theme.ink
                font.pixelSize: 14
                wrapMode: Text.WordWrap
            }
            Text {
                Layout.fillWidth: true
                text: workspace.pendingUpgradePath
                color: Design.muted(Theme.dark)
                font.pixelSize: 12
                wrapMode: Text.WrapAnywhere
                textFormat: Text.PlainText
            }
            Text {
                Layout.fillWidth: true
                text: qsTr("With Hasu closed, make a complete copy of the workspace folder before continuing. A question export is not a backup: it omits examination history, results, profiles, revisions, study sets and review schedules. To downgrade later, restore the closed copy; never lower a database schema version manually.")
                color: Design.muted(Theme.dark)
                font.pixelSize: 13
                wrapMode: Text.WordWrap
            }
            CheckBox {
                id: backupAcknowledged
                objectName: "workspaceBackupAcknowledged"
                Layout.fillWidth: true
                text: qsTr("I have made a complete backup while this workspace was closed.")
                Accessible.name: text
            }
            RowLayout {
                Layout.fillWidth: true
                Item { Layout.fillWidth: true }
                Action {
                    objectName: "cancelWorkspaceUpgrade"
                    emphasized: false
                    text: qsTr("Cancel")
                    onClicked: {
                        workspace.cancelWorkspaceUpgrade()
                        workspaceUpgradeWarning.close()
                    }
                }
                Action {
                    objectName: "confirmWorkspaceUpgrade"
                    text: qsTr("Continue")
                    enabled: backupAcknowledged.checked
                    onClicked: {
                        workspaceUpgradeWarning.close()
                        workspace.confirmWorkspaceUpgrade()
                    }
                }
            }
        }
    }

    Connections {
        target: workspace
        function onChanged() {
            if (workspace.upgradeWarningRequired && !workspaceUpgradeWarning.visible)
                workspaceUpgradeWarning.open()
        }
    }

    Rectangle {
        id: errorBanner
        z: 80
        visible: app.error.length > 0
        anchors.top: parent.top
        anchors.topMargin: 18
        anchors.horizontalCenter: parent.horizontalCenter
        width: Math.min(720, parent.width - 48)
        height: 50
        radius: 25
        color: Theme.dark ? "#f22a1b2c" : "#fafff1f3"
        border.width: dismissError.activeFocus ? 2 : 1
        border.color: Design.negative(Theme.dark)
        opacity: visible ? 1 : 0
        Behavior on opacity { NumberAnimation { duration: Theme.reducedMotion ? 0 : 160 } }

        RowLayout {
            anchors.fill: parent
            anchors.leftMargin: 18
            anchors.rightMargin: 10
            spacing: 10
            Text {
                Layout.fillWidth: true
                text: app.error
                color: Theme.ink
                font.pixelSize: 13
                elide: Text.ElideRight
                textFormat: Text.PlainText
                Accessible.role: Accessible.AlertMessage
            }
            Text {
                id: dismissError
                objectName: "dismissError"
                text: qsTr("Dismiss")
                color: Design.negative(Theme.dark)
                font.pixelSize: 12
                font.weight: Font.DemiBold
                activeFocusOnTab: true
                Accessible.role: Accessible.Button
                Accessible.name: qsTr("Dismiss error message")
                Accessible.onPressAction: app.clearError()
                Keys.onReturnPressed: app.clearError()
                Keys.onSpacePressed: app.clearError()
            }
        }
        TapHandler { onTapped: app.clearError() }
    }

    function screenUrl(name) {
        var files = {
            "onboarding": "screens/Onboarding.qml",
            "dashboard": "screens/Dashboard.qml",
            "bank": "screens/BankScreen.qml",
            "transfer": "screens/TransferScreen.qml",
            "sets": "screens/SetsScreen.qml",
            "setWizard": "screens/SetWizard.qml",
            "examSetup": "screens/ExamSetup.qml",
            "exam": "screens/ExamScreen.qml",
            "results": "screens/ResultsScreen.qml",
            "progress": "screens/ProgressScreen.qml",
            "settings": "screens/SettingsScreen.qml"
        }
        return Qt.resolvedUrl(files[name] ? files[name] : files.dashboard)
    }

    function propertiesWithNav(properties) {
        var result = {}
        if (properties) {
            for (var key in properties)
                result[key] = properties[key]
        }
        result.nav = window
        return result
    }

    function push(name, properties) {
        stack.push(screenUrl(name), propertiesWithNav(properties))
    }

    function replaceScreen(name, properties, immediate) {
        if (immediate)
            stack.replace(null, screenUrl(name), propertiesWithNav(properties), StackView.Immediate)
        else
            stack.replace(null, screenUrl(name), propertiesWithNav(properties))
    }

    function showRoot(name) {
        if (name === "dashboard" || name === "bank" || name === "sets"
                || name === "progress" || name === "settings")
            selectedTab = name
        while (stack.depth > 1)
            stack.pop(null, StackView.Immediate)
        if (stack.currentItem && stack.currentItem.screenName === name)
            return
        replaceScreen(name, {}, true)
    }

    function back() {
        if (stack.depth > 1)
            stack.pop()
    }

    function tab(name) {
        showRoot(name)
    }

    function notify(text) {
        toast.show(text)
    }

    Connections {
        target: exam
        function onStarted() { window.replaceScreen("exam") }
        function onSessionCompleted(session) { window.replaceScreen("results") }
        function onFailed(message) { window.notify(message) }
    }

    Connections {
        target: transfer
        function onImported(added) {
            window.notify(qsTr("Imported %1 question(s).").arg(added))
        }
        function onExported(count, path) {
            window.notify(qsTr("Exported %1 question(s).").arg(count))
        }
    }

    Connections {
        target: app
        function onFirstRunChanged() {
            if (app.firstRun) {
                if (window.screen !== "onboarding")
                    window.showRoot("onboarding")
            } else if (window.screen === "onboarding") {
                window.showRoot("dashboard")
            }
        }
    }
}
