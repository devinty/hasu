import QtQuick
import QtQuick.Controls
import QtQuick.Window
import QtQuick.Layouts
import QtQuick.Dialogs
import Hasu.Motion 1.0
import "../Design.js" as Design
import "../components"

Item {
    id: root
    property var nav: null
    property string screenName: "sets"
    property var importJobId: 0

    Connections {
        target: sets
        function onImportFinished(jobId, result) {
            if (jobId !== root.importJobId)
                return
            root.importJobId = 0
            nav.notify(result.ok ? qsTr("Study set imported.") : result.error)
        }
    }

    FileDialog {
        id: profileDialog
        title: qsTr("Import a study set")
        nameFilters: [qsTr("Study set profiles (*.json)"), qsTr("All files (*)")]
        onAccepted: {
            root.importJobId = sets.importProfile(selectedFile)
            if (root.importJobId === 0)
                nav.notify(sets.error)
        }
    }

    ColumnLayout {
        anchors.fill: parent
        anchors.leftMargin: 32
        anchors.rightMargin: 32
        anchors.topMargin: 32
        anchors.bottomMargin: 104
        spacing: 16

        RowLayout {
            Layout.fillWidth: true
            spacing: 16

            ColumnLayout {
                spacing: 2
                Text {
                    text: qsTr("STUDY SETS")
                    color: Design.muted(Theme.dark)
                    font.pixelSize: 11
                    font.weight: Font.DemiBold
                    font.letterSpacing: 1.6
                }
                RowLayout {
                    spacing: 10
                    Text {
                        text: qsTr("Saved configurations")
                        color: Theme.ink
                        font.pixelSize: 34
                        font.weight: Font.Bold
                    }
                    Chip {
                        text: qsTr("%1 saved").arg(sets.count)
                        tint: Design.accentViolet(Theme.dark)
                    }
                }
            }

            Item { Layout.fillWidth: true }

            Action {
                emphasized: false
                text: qsTr("Import set")
                enabled: !sets.busy && workspace.open
                onClicked: profileDialog.open()
            }
            Action {
                objectName: "newSet"
                text: qsTr("New study set")
                enabled: workspace.open && !workspace.busy && !sets.busy
                onClicked: nav.push("setWizard")
            }
        }

        Text {
            Layout.fillWidth: true
            text: qsTr("A study set stores an examination blueprint: how many questions, which response types and how the bank is balanced. Kernel validates and saves it; launching a set still selects and scores in Kernel.")
            color: Design.muted(Theme.dark)
            font.pixelSize: 14
            wrapMode: Text.WordWrap
        }

        Surface {
            Layout.fillWidth: true
            Layout.fillHeight: true

            ListView {
                id: list
                anchors.fill: parent
                clip: true
                spacing: 8
                model: sets

                delegate: Rectangle {
                    required property int index
                    required property string id
                    required property string name
                    required property int count
                    required property string mode
                    required property string types
                    required property string summary
                    required property string format
                    required property var payload

                    width: list.width
                    height: 96
                    radius: 18
                    color: hover.hovered ? Design.glassStrong(Theme.dark) : Design.glass(Theme.dark)
                    border.width: 1
                    border.color: Design.hairline(Theme.dark)
                    Behavior on color { ColorAnimation { duration: Theme.reducedMotion ? 0 : 140 } }
                    HoverHandler { id: hover }

                    RowLayout {
                        anchors.fill: parent
                        anchors.leftMargin: 18
                        anchors.rightMargin: 14
                        spacing: 16

                        Rectangle {
                            width: 44
                            height: 44
                            radius: 14
                            color: Design.accentVioletSoft(Theme.dark)
                            Text {
                                anchors.centerIn: parent
                                text: count
                                color: Design.accentViolet(Theme.dark)
                                font.pixelSize: 16
                                font.weight: Font.Bold
                            }
                        }

                        ColumnLayout {
                            Layout.fillWidth: true
                            spacing: 3
                            RowLayout {
                                spacing: 8
                                Text {
                                    text: name
                                    color: Theme.ink
                                    font.pixelSize: 16
                                    font.weight: Font.DemiBold
                                    elide: Text.ElideRight
                                    textFormat: Text.PlainText
                                }
                                Chip {
                                    text: format === "portable" ? qsTr("Portable") : qsTr("Native")
                                    tint: format === "portable" ? Design.accentViolet(Theme.dark)
                                                                : Design.muted(Theme.dark)
                                    implicitHeight: 22
                                }
                            }
                            Text {
                                Layout.fillWidth: true
                                text: summary
                                color: Design.muted(Theme.dark)
                                font.pixelSize: 12
                                elide: Text.ElideRight
                                textFormat: Text.PlainText
                            }
                            Text {
                                Layout.fillWidth: true
                                text: {
                                    var parts = []
                                    if (mode.length > 0) parts.push(qsTr("Mode: %1").arg(mode))
                                    if (payload.adaptive) parts.push(qsTr("Adaptive order"))
                                    if (payload.section) parts.push(payload.section)
                                    if (payload.exam) parts.push(payload.exam)
                                    return parts.join(" · ")
                                }
                                color: Design.faint(Theme.dark)
                                font.pixelSize: 11
                                elide: Text.ElideRight
                                textFormat: Text.PlainText
                            }
                        }

                        Action {
                            emphasized: false
                            text: qsTr("Edit")
                            implicitHeight: 40
                            onClicked: nav.push("setWizard", { initialPayload: payload })
                        }
                        Action {
                            text: qsTr("Practise")
                            implicitHeight: 40
                            onClicked: nav.push("examSetup", { profilePayload: payload })
                        }
                    }
                }

                Text {
                    anchors.centerIn: parent
                    width: parent.width - 80
                    visible: sets.loaded && sets.count === 0 && !sets.busy
                    text: qsTr("No saved study sets yet. Build one in four short steps: scope, size, balance, name.")
                    color: Design.muted(Theme.dark)
                    font.pixelSize: 15
                    wrapMode: Text.WordWrap
                    horizontalAlignment: Text.AlignHCenter
                }

                Text {
                    anchors.centerIn: parent
                    width: parent.width - 80
                    visible: workspace.open && !sets.loaded && sets.error.length === 0
                    text: qsTr("Loading saved study sets…")
                    color: Design.muted(Theme.dark)
                    font.pixelSize: 15
                    horizontalAlignment: Text.AlignHCenter
                }

                Text {
                    anchors.centerIn: parent
                    width: parent.width - 80
                    visible: !workspace.open
                    text: qsTr("Open a workspace to view saved study sets.")
                    color: Design.muted(Theme.dark)
                    font.pixelSize: 15
                    horizontalAlignment: Text.AlignHCenter
                }
            }
        }

        Text {
            Layout.fillWidth: true
            visible: sets.error.length > 0
            text: sets.error
            color: Design.negative(Theme.dark)
            font.pixelSize: 13
            wrapMode: Text.WordWrap
            textFormat: Text.PlainText
        }
    }
}
