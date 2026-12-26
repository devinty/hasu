import QtQuick
import QtQuick.Controls
import QtQuick.Layouts
import QtQuick.Dialogs
import QtQuick.Window
import Hasu.Motion 1.0
import "../Design.js" as Design
import "../components"

Item {
    id: root
    property var nav: null
    property string screenName: "onboarding"
    property int step: 0

    function finish(importFirst) {
        app.completeOnboarding()
        if (importFirst)
            Qt.callLater(function () { nav.push("transfer") })
    }

    FolderDialog {
        id: picker
        options: FolderDialog.DontUseNativeDialog
        objectName: "workspaceFolderDialog"
        title: qsTr("Choose a workspace folder")
        currentFolder: workspace.directory
        onAccepted: app.changeWorkspace(selectedFolder)
    }

    Surface {
        id: card
        width: Math.min(880, root.width - 64)
        height: Math.min(640, root.height - 64)
        anchors.centerIn: parent

        ColumnLayout {
            anchors.fill: parent
            anchors.margins: 6
            spacing: 16

            RowLayout {
                Layout.fillWidth: true
                spacing: 10

                Text {
                    text: "HASU"
                    color: Design.accentBlue(Theme.dark)
                    font.pixelSize: 13
                    font.weight: Font.Bold
                    font.letterSpacing: 5
                }
                Item { Layout.fillWidth: true }
                Repeater {
                    model: 3
                    Rectangle {
                        width: index === root.step ? 26 : 8
                        height: 8
                        radius: 4
                        color: index === root.step ? Design.accentBlue(Theme.dark)
                                                     : Design.hairline(Theme.dark)
                        Behavior on width {
                            enabled: !Theme.reducedMotion
                            Spring {}
                        }
                    }
                }
            }

            Rectangle {
                Layout.fillWidth: true
                height: 1
                color: Design.hairline(Theme.dark)
            }

            Item {
                Layout.fillWidth: true
                Layout.fillHeight: true

                ColumnLayout {
                    anchors.fill: parent
                    visible: opacity > 0.01
                    opacity: root.step === 0 ? 1 : 0
                    Behavior on opacity { NumberAnimation { duration: Theme.reducedMotion ? 0 : 200 } }
                    spacing: 14

                    Text {
                        text: qsTr("LOCAL-FIRST STUDY")
                        color: Design.muted(Theme.dark)
                        font.pixelSize: 11
                        font.weight: Font.DemiBold
                        font.letterSpacing: 1.6
                    }
                    Text {
                        Layout.fillWidth: true
                        text: qsTr("Study,\nbeautifully.")
                        color: Theme.ink
                        font.pixelSize: 56
                        font.weight: Font.Bold
                        lineHeight: 0.92
                        textFormat: Text.PlainText
                    }
                    Text {
                        Layout.fillWidth: true
                        Layout.maximumWidth: 600
                        text: qsTr("Hasu is a calm, animated workspace for your own questions. A local SQLite workspace keeps questions, results and learning evidence on this machine.")
                        color: Design.muted(Theme.dark)
                        font.pixelSize: 16
                        wrapMode: Text.WordWrap
                        lineHeight: 1.25
                    }
                    RowLayout {
                        spacing: 8
                        Chip { text: qsTr("Your files stay local") }
                        Chip { text: qsTr("Kernel scores") }
                        Chip { text: qsTr("Motion animates") }
                    }
                    Item { Layout.fillHeight: true }
                    RowLayout {
                        spacing: 12
                        Action {
                            objectName: "onboardingBegin"
                            text: qsTr("Begin")
                            implicitWidth: 160
                            onClicked: root.step = 1
                        }
                        Text {
                            Layout.fillWidth: true
                            text: qsTr("No account. No bundled question banks.")
                            color: Design.faint(Theme.dark)
                            font.pixelSize: 12
                            horizontalAlignment: Text.AlignRight
                        }
                    }
                }

                ColumnLayout {
                    anchors.fill: parent
                    visible: opacity > 0.01
                    opacity: root.step === 1 ? 1 : 0
                    Behavior on opacity { NumberAnimation { duration: Theme.reducedMotion ? 0 : 200 } }
                    spacing: 14

                    Text {
                        text: qsTr("STEP 2")
                        color: Design.muted(Theme.dark)
                        font.pixelSize: 11
                        font.weight: Font.DemiBold
                        font.letterSpacing: 1.6
                    }
                    Text {
                        Layout.fillWidth: true
                        text: qsTr("Choose a workspace")
                        color: Theme.ink
                        font.pixelSize: 40
                        font.weight: Font.Bold
                        textFormat: Text.PlainText
                    }
                    Text {
                        Layout.fillWidth: true
                        Layout.maximumWidth: 620
                        text: qsTr("Desktop remembers this folder. Kernel owns the database inside it and reopens your question count and latest result next time.")
                        color: Design.muted(Theme.dark)
                        font.pixelSize: 15
                        wrapMode: Text.WordWrap
                    }

                    Field {
                        Layout.fillWidth: true
                        readOnly: true
                        placeholderText: qsTr("No folder selected")
                        text: workspace.open ? workspace.path : ""
                    }

                    RowLayout {
                        spacing: 12
                        Action {
                            objectName: "onboardingChoose"
                            text: qsTr("Choose folder")
                            implicitWidth: 180
                            enabled: !workspace.busy
                            onClicked: picker.open()
                        }
                        Action {
                            objectName: "onboardingSuggested"
                            emphasized: false
                            text: qsTr("Use suggested folder")
                            enabled: !workspace.busy
                            onClicked: app.changeWorkspace(QUrl.fromLocalFile(app.suggestedWorkspace))
                        }
                    }

                    Text {
                        Layout.fillWidth: true
                        visible: workspace.busy
                        text: qsTr("Opening workspace…")
                        color: Design.muted(Theme.dark)
                        font.pixelSize: 13
                    }

                    Text {
                        Layout.fillWidth: true
                        visible: workspace.error.length > 0
                        text: workspace.error
                        color: Design.negative(Theme.dark)
                        font.pixelSize: 13
                        wrapMode: Text.WordWrap
                        textFormat: Text.PlainText
                    }

                    Item { Layout.fillHeight: true }

                    RowLayout {
                        Layout.fillWidth: true
                        spacing: 12
                        Action {
                            emphasized: false
                            text: qsTr("Back")
                            onClicked: root.step = 0
                        }
                        Item { Layout.fillWidth: true }
                        Action {
                            objectName: "onboardingNext"
                            text: qsTr("Continue")
                            enabled: workspace.open && !workspace.busy
                            implicitWidth: 170
                            onClicked: root.step = 2
                        }
                    }
                }

                ColumnLayout {
                    anchors.fill: parent
                    visible: opacity > 0.01
                    opacity: root.step === 2 ? 1 : 0
                    Behavior on opacity { NumberAnimation { duration: Theme.reducedMotion ? 0 : 200 } }
                    spacing: 14

                    Text {
                        text: qsTr("STEP 3")
                        color: Design.muted(Theme.dark)
                        font.pixelSize: 11
                        font.weight: Font.DemiBold
                        font.letterSpacing: 1.6
                    }
                    Text {
                        Layout.fillWidth: true
                        text: qsTr("Make it yours")
                        color: Theme.ink
                        font.pixelSize: 40
                        font.weight: Font.Bold
                        textFormat: Text.PlainText
                    }
                    Text {
                        Layout.fillWidth: true
                        Layout.maximumWidth: 620
                        text: qsTr("Follow the system appearance or pin light or dark. Motion respects the reduced-motion preference everywhere.")
                        color: Design.muted(Theme.dark)
                        font.pixelSize: 15
                        wrapMode: Text.WordWrap
                    }

                    RowLayout {
                        spacing: 10
                        Action {
                            objectName: "themeSystem"
                            text: qsTr("System")
                            emphasized: settings.themeMode === 0
                            onClicked: settings.themeMode = 0
                        }
                        Action {
                            objectName: "themeLight"
                            text: qsTr("Light")
                            emphasized: settings.themeMode === 1
                            onClicked: settings.themeMode = 1
                        }
                        Action {
                            objectName: "themeDark"
                            text: qsTr("Dark")
                            emphasized: settings.themeMode === 2
                            onClicked: settings.themeMode = 2
                        }
                    }

                    RowLayout {
                        Layout.fillWidth: true
                        Layout.maximumWidth: 620
                        spacing: 16
                        ColumnLayout {
                            Layout.fillWidth: true
                            spacing: 2
                            Text {
                                text: qsTr("Reduce motion")
                                color: Theme.ink
                                font.pixelSize: 15
                                font.weight: Font.DemiBold
                            }
                            Text {
                                text: qsTr("Springs and ambient drift resolve immediately.")
                                color: Design.muted(Theme.dark)
                                font.pixelSize: 12
                                wrapMode: Text.WordWrap
                            }
                        }
                        Toggle {
                            objectName: "reducedMotion"
                            checked: settings.reducedMotion
                            onToggled: settings.reducedMotion = checked
                            accessibleName: qsTr("Reduce motion")
                        }
                    }

                    Item { Layout.fillHeight: true }

                    RowLayout {
                        Layout.fillWidth: true
                        spacing: 12
                        Action {
                            emphasized: false
                            text: qsTr("Back")
                            onClicked: root.step = 1
                        }
                        Text {
                            Layout.fillWidth: true
                            text: qsTr("Workspace: %1").arg(workspace.path)
                            color: Design.faint(Theme.dark)
                            font.pixelSize: 12
                            elide: Text.ElideLeft
                            textFormat: Text.PlainText
                        }
                        Action {
                            objectName: "onboardingFinish"
                            text: qsTr("Start studying")
                            enabled: workspace.open && !workspace.busy
                            implicitWidth: 190
                            onClicked: root.finish(false)
                        }
                    }
                }
            }
        }
    }
}
