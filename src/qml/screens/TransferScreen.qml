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
    property string screenName: "transfer"

    FileDialog {
        id: importDialog
        title: qsTr("Import questions")
        nameFilters: [qsTr("Question files (*.json *.jsonl *.csv)"), qsTr("All files (*)")]
        onAccepted: transfer.importUrl(selectedFile)
    }

    FileDialog {
        id: exportDialog
        title: qsTr("Export question bank")
        fileMode: FileDialog.SaveFile
        defaultSuffix: "json"
        nameFilters: [qsTr("JSON files (*.json)")]
        onAccepted: transfer.exportUrl(selectedFile)
    }

    ScrollView {
        anchors.fill: parent
        anchors.bottomMargin: 104
        contentWidth: availableWidth
        clip: true
        ScrollBar.horizontal.policy: ScrollBar.AlwaysOff

        ColumnLayout {
            width: Math.min(1120, parent.width - 64)
            x: (parent.width - width) / 2
            spacing: 18

            ColumnLayout {
                Layout.topMargin: 40
                Layout.fillWidth: true
                spacing: 2
                Text {
                    text: qsTr("TRANSFER")
                    color: Design.muted(Theme.dark)
                    font.pixelSize: 11
                    font.weight: Font.DemiBold
                    font.letterSpacing: 1.6
                }
                Text {
                    text: qsTr("Import and export")
                    color: Theme.ink
                    font.pixelSize: 34
                    font.weight: Font.Bold
                }
                Text {
                    Layout.fillWidth: true
                    text: qsTr("Kernel parses your file, preserves every original record and stores derived scoring projections. Desktop only reads and writes the surrounding file.")
                    color: Design.muted(Theme.dark)
                    font.pixelSize: 14
                    wrapMode: Text.WordWrap
                }
            }

            RowLayout {
                Layout.fillWidth: true
                Layout.fillHeight: true
                spacing: 18

                Surface {
                    Layout.fillWidth: true
                    Layout.preferredHeight: 430

                    DropArea {
                        anchors.fill: parent
                        onDropped: function (drop) {
                            if (drop.urls.length > 0)
                                transfer.importUrl(drop.urls[0])
                        }
                    }

                    ColumnLayout {
                        anchors.fill: parent
                        spacing: 10

                        Text {
                            text: qsTr("IMPORT")
                            color: Design.muted(Theme.dark)
                            font.pixelSize: 11
                            font.weight: Font.DemiBold
                            font.letterSpacing: 1.6
                        }
                        Text {
                            text: qsTr("Bring your questions")
                            color: Theme.ink
                            font.pixelSize: 24
                            font.weight: Font.DemiBold
                        }
                        Text {
                            Layout.fillWidth: true
                            text: qsTr("Drop a file here, or choose one. JSON objects, nested collections, arrays, JSON Lines and header CSV are accepted.")
                            color: Design.muted(Theme.dark)
                            font.pixelSize: 14
                            wrapMode: Text.WordWrap
                        }
                        Flow {
                            Layout.fillWidth: true
                            spacing: 6
                            Chip { text: ".json" }
                            Chip { text: ".jsonl" }
                            Chip { text: ".csv" }
                            Chip { text: qsTr("32 MiB max") }
                        }

                        Item { Layout.fillHeight: true }

                        Rectangle {
                            Layout.fillWidth: true
                            height: 6
                            radius: 3
                            color: Design.hairline(Theme.dark)
                            visible: transfer.busy
                            Rectangle {
                                width: parent.width * Math.max(0, Math.min(1, transfer.progress))
                                height: parent.height
                                radius: 3
                                color: Design.accentBlue(Theme.dark)
                                Behavior on width {
                                    enabled: !Theme.reducedMotion
                                    NumberAnimation { duration: 180 }
                                }
                            }
                        }
                        Text {
                            Layout.fillWidth: true
                            visible: transfer.busy && transfer.progress === 0
                            text: qsTr("Reading and validating…")
                            color: Design.faint(Theme.dark)
                            font.pixelSize: 12
                        }
                        Text {
                            Layout.fillWidth: true
                            visible: transfer.status.length > 0 && !transfer.busy
                            text: transfer.status
                            color: Design.positive(Theme.dark)
                            font.pixelSize: 13
                            wrapMode: Text.WordWrap
                            textFormat: Text.PlainText
                        }
                        Text {
                            Layout.fillWidth: true
                            visible: transfer.error.length > 0
                            text: transfer.error
                            color: Design.negative(Theme.dark)
                            font.pixelSize: 13
                            wrapMode: Text.WordWrap
                            textFormat: Text.PlainText
                        }

                        RowLayout {
                            spacing: 10
                            Action {
                                objectName: "importButton"
                                text: transfer.busy ? qsTr("Importing…") : qsTr("Choose file")
                                enabled: !transfer.busy && workspace.open
                                onClicked: importDialog.open()
                            }
                            Action {
                                objectName: "cancelImport"
                                emphasized: false
                                visible: transfer.cancellable
                                text: qsTr("Cancel")
                                onClicked: transfer.cancel()
                            }
                        }
                        Text {
                            Layout.fillWidth: true
                            text: qsTr("Original question content is never rewritten on import.")
                            color: Design.faint(Theme.dark)
                            font.pixelSize: 11
                            wrapMode: Text.WordWrap
                        }
                    }
                }

                Surface {
                    Layout.fillWidth: true
                    Layout.preferredHeight: 430

                    ColumnLayout {
                        anchors.fill: parent
                        spacing: 10

                        Text {
                            text: qsTr("EXPORT")
                            color: Design.muted(Theme.dark)
                            font.pixelSize: 11
                            font.weight: Font.DemiBold
                            font.letterSpacing: 1.6
                        }
                        Text {
                            text: qsTr("Take your bank with you")
                            color: Theme.ink
                            font.pixelSize: 24
                            font.weight: Font.DemiBold
                        }
                        Text {
                            Layout.fillWidth: true
                            text: qsTr("Create a portable JSON export. Kernel keeps row order, original record values and inherited context wrappers.")
                            color: Design.muted(Theme.dark)
                            font.pixelSize: 14
                            wrapMode: Text.WordWrap
                        }

                        Rectangle {
                            Layout.fillWidth: true
                            implicitHeight: 96
                            radius: 16
                            color: Design.glass(Theme.dark)
                            border.width: 1
                            border.color: Design.hairline(Theme.dark)
                            ColumnLayout {
                                anchors.fill: parent
                                anchors.margins: 14
                                spacing: 2
                                Text {
                                    text: workspace.questionCount
                                    color: Theme.ink
                                    font.pixelSize: 28
                                    font.weight: Font.Bold
                                }
                                Text {
                                    text: qsTr("questions in this workspace")
                                    color: Design.muted(Theme.dark)
                                    font.pixelSize: 12
                                }
                            }
                        }

                        Item { Layout.fillHeight: true }

                        Text {
                            Layout.fillWidth: true
                            visible: transfer.status.length > 0 && !transfer.busy && !transfer.error.length
                            text: transfer.status
                            color: Design.positive(Theme.dark)
                            font.pixelSize: 13
                            wrapMode: Text.WordWrap
                            textFormat: Text.PlainText
                        }

                        RowLayout {
                            spacing: 10
                            Action {
                                objectName: "exportButton"
                                text: qsTr("Export bank")
                                enabled: !transfer.busy && workspace.questionCount > 0
                                onClicked: exportDialog.open()
                            }
                        }
                        Text {
                            Layout.fillWidth: true
                            text: qsTr("Export writes a local file. Nothing leaves this machine.")
                            color: Design.faint(Theme.dark)
                            font.pixelSize: 11
                            wrapMode: Text.WordWrap
                        }
                    }
                }
            }

            Surface {
                Layout.fillWidth: true
                Layout.preferredHeight: 116
                RowLayout {
                    anchors.fill: parent
                    spacing: 14
                    Text {
                        text: "◇"
                        color: Design.accentViolet(Theme.dark)
                        font.pixelSize: 34
                    }
                    ColumnLayout {
                        Layout.fillWidth: true
                        spacing: 2
                        Text {
                            text: qsTr("What makes a question eligible?")
                            color: Theme.ink
                            font.pixelSize: 15
                            font.weight: Font.DemiBold
                        }
                        Text {
                            Layout.fillWidth: true
                            text: qsTr("Kernel requires a nonempty prompt and a supported answer shape. Unresolved answer keys stay in the bank but are excluded from examinations.")
                            color: Design.muted(Theme.dark)
                            font.pixelSize: 13
                            wrapMode: Text.WordWrap
                        }
                    }
                }
            }

            Item { Layout.preferredHeight: 110 }
        }
    }
}
