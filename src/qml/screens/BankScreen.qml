import QtQuick
import QtQuick.Controls
import QtQuick.Window
import QtQuick.Layouts
import Hasu.Motion 1.0
import "../Design.js" as Design
import "../components"

Item {
    id: root
    property var nav: null
    property string screenName: "bank"
    property bool showRaw: false
    readonly property var detail: list.currentIndex >= 0 ? bankFilter.at(list.currentIndex) : ({})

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
                    text: qsTr("QUESTION BANK")
                    color: Design.muted(Theme.dark)
                    font.pixelSize: 11
                    font.weight: Font.DemiBold
                    font.letterSpacing: 1.6
                }
                RowLayout {
                    spacing: 10
                    Text {
                        text: qsTr("Question bank")
                        color: Theme.ink
                        font.pixelSize: 34
                        font.weight: Font.Bold
                    }
                    Chip {
                        text: qsTr("%1 total").arg(bank.count)
                        tint: Design.accentBlue(Theme.dark)
                    }
                }
            }

            Item { Layout.fillWidth: true }

            Field {
                objectName: "bankSearch"
                Layout.preferredWidth: 340
                placeholderText: qsTr("Search prompts, labels and choices")
                onTextChanged: bankFilter.search = text
                Accessible.name: qsTr("Search question bank")
            }

            Action {
                emphasized: false
                text: qsTr("Import")
                onClicked: nav.push("transfer")
            }
        }

        Text {
            objectName: "bankStatus"
            Layout.fillWidth: true
            visible: workspace.busy || bank.busy && bank.count > 0
                     || bank.error.length > 0 && bank.count > 0
            text: workspace.busy ? qsTr("Opening workspace…")
                  : bank.busy ? qsTr("Loading question bank…") : bank.error
            color: bank.error.length > 0 && !bank.busy
                   ? Design.negative(Theme.dark) : Design.muted(Theme.dark)
            font.pixelSize: 13
            wrapMode: Text.WordWrap
            textFormat: Text.PlainText
        }

        RowLayout {
            Layout.fillWidth: true
            Layout.fillHeight: true
            spacing: 16

            Surface {
                Layout.preferredWidth: Math.max(360, root.width * 0.36)
                Layout.fillHeight: true

                ColumnLayout {
                    anchors.fill: parent
                    spacing: 10

                    Flow {
                        Layout.fillWidth: true
                        spacing: 6
                        Chip {
                            interactive: true
                            text: qsTr("All")
                            tint: bankFilter.section.length === 0 ? Design.accentBlue(Theme.dark)
                                                                  : Design.muted(Theme.dark)
                            fill: bankFilter.section.length === 0 ? Design.accentBlueSoft(Theme.dark)
                                                                   : "transparent"
                            onTapped: bankFilter.section = ""
                        }
                        Repeater {
                            model: bank.sections
                            delegate: Chip {
                                required property string modelData
                                interactive: true
                                text: modelData
                                tint: bankFilter.section === modelData ? Design.accentBlue(Theme.dark)
                                                                       : Design.muted(Theme.dark)
                                fill: bankFilter.section === modelData ? Design.accentBlueSoft(Theme.dark)
                                                                       : "transparent"
                                onTapped: bankFilter.section = bankFilter.section === modelData ? "" : modelData
                            }
                        }
                    }

                    Rectangle {
                        Layout.fillWidth: true
                        height: 1
                        color: Design.hairline(Theme.dark)
                    }

                    ListView {
                        id: list
                        objectName: "bankList"
                        Layout.fillWidth: true
                        Layout.fillHeight: true
                        clip: true
                        spacing: 4
                        model: bankFilter
                        keyNavigationEnabled: true
                        activeFocusOnTab: true
                        Accessible.role: Accessible.List
                        Accessible.name: qsTr("Question bank")
                        currentIndex: bankFilter.count > 0 ? 0 : -1
                        ScrollBar.vertical: ScrollBar {}

                        delegate: Rectangle {
                            id: rowItem
                            required property int index
                            required property var row
                            required property string title
                            required property string section
                            required property string type
                            objectName: "bankRow-" + index
                            width: list.width
                            height: 76
                            radius: 14
                            Accessible.role: Accessible.ListItem
                            Accessible.name: rowItem.title
                            Accessible.onPressAction: {
                                list.currentIndex = rowItem.index
                                list.forceActiveFocus()
                            }
                            color: ListView.isCurrentItem ? Design.selected(Theme.dark)
                                                         : hover.hovered ? Design.hover(Theme.dark)
                                                                         : "transparent"
                            border.width: list.activeFocus && ListView.isCurrentItem ? 2 : 0
                            border.color: Design.accentBlue(Theme.dark)
                            Behavior on color {
                                ColorAnimation { duration: Theme.reducedMotion ? 0 : 130 }
                            }

                            HoverHandler { id: hover }

                            ColumnLayout {
                                anchors.fill: parent
                                anchors.leftMargin: 12
                                anchors.rightMargin: 12
                                anchors.topMargin: 10
                                anchors.bottomMargin: 10
                                spacing: 2
                                Text {
                                    Layout.fillWidth: true
                                    text: rowItem.title
                                    color: Theme.ink
                                    font.pixelSize: 14
                                    font.weight: Font.DemiBold
                                    elide: Text.ElideRight
                                    textFormat: Text.PlainText
                                }
                                Text {
                                    Layout.fillWidth: true
                                    text: {
                                        var parts = []
                                        if (rowItem.section.length > 0) parts.push(rowItem.section)
                                        if (rowItem.type.length > 0) parts.push(rowItem.type)
                                        return parts.length > 0 ? parts.join(" · ") : qsTr("Unclassified")
                                    }
                                    color: Design.muted(Theme.dark)
                                    font.pixelSize: 12
                                    elide: Text.ElideRight
                                    textFormat: Text.PlainText
                                }
                            }
                            TapHandler {
                                onTapped: {
                                    list.currentIndex = rowItem.index
                                    list.forceActiveFocus()
                                }
                            }
                        }

                        Text {
                            anchors.centerIn: parent
                            width: parent.width - 40
                            objectName: "bankEmptyState"
                            visible: bankFilter.count === 0
                            text: workspace.busy ? qsTr("Opening workspace…")
                                  : !workspace.open ? qsTr("Choose a workspace to view its questions.")
                                  : bank.busy ? qsTr("Loading questions…")
                                  : bank.error.length > 0 ? bank.error
                                  : !bank.loaded ? qsTr("Waiting for question data…")
                                  : bank.count === 0 ? qsTr("No questions yet. Import a file to begin.")
                                  : qsTr("Nothing matches this search.")
                            color: bank.error.length > 0 && !bank.busy
                                   ? Design.negative(Theme.dark) : Design.muted(Theme.dark)
                            font.pixelSize: 14
                            wrapMode: Text.WordWrap
                            horizontalAlignment: Text.AlignHCenter
                            textFormat: Text.PlainText
                        }
                    }
                }
            }

            Surface {
                objectName: "bankDetail"
                Layout.fillWidth: true
                Layout.fillHeight: true

                ScrollView {
                    anchors.fill: parent
                    clip: true
                    ScrollBar.horizontal.policy: ScrollBar.AlwaysOff

                    ColumnLayout {
                        width: parent.width
                        spacing: 14

                        Text {
                            Layout.fillWidth: true
                            visible: !root.showRaw && detail.title !== undefined
                            text: detail.title !== undefined ? detail.title : ""
                            color: Theme.ink
                            font.pixelSize: 26
                            font.weight: Font.Bold
                            wrapMode: Text.WordWrap
                            textFormat: Text.PlainText
                        }

                        Flow {
                            Layout.fillWidth: true
                            spacing: 6
                            visible: !root.showRaw && detail.title !== undefined
                            Repeater {
                                model: detail.title !== undefined
                                       ? [detail.type, detail.section, detail.topic, detail.exam].filter(function (v) {
                                           return v !== undefined && v.length > 0
                                       })
                                       : []
                                delegate: Chip {
                                    required property string modelData
                                    text: modelData
                                    tint: Design.muted(Theme.dark)
                                }
                            }
                        }

                        Text {
                            Layout.fillWidth: true
                            visible: !root.showRaw && detail.body !== undefined && detail.body.length > 0
                            text: detail.body !== undefined ? detail.body : ""
                            color: Design.muted(Theme.dark)
                            font.pixelSize: 15
                            font.italic: true
                            wrapMode: Text.WordWrap
                            textFormat: Text.PlainText
                        }

                        Text {
                            Layout.fillWidth: true
                            visible: !root.showRaw && detail.choices !== undefined && detail.choices.length > 0
                            text: qsTr("Choices")
                            color: Design.muted(Theme.dark)
                            font.pixelSize: 11
                            font.weight: Font.DemiBold
                            font.letterSpacing: 1.4
                        }

                        Repeater {
                            model: !root.showRaw && detail.choices !== undefined ? detail.choices : []
                            delegate: Rectangle {
                                required property int index
                                required property string modelData
                                Layout.fillWidth: true
                                implicitHeight: 44
                                radius: 12
                                color: Design.glass(Theme.dark)
                                border.width: 1
                                border.color: Design.hairline(Theme.dark)
                                RowLayout {
                                    anchors.fill: parent
                                    anchors.leftMargin: 12
                                    spacing: 10
                                    Rectangle {
                                        width: 24
                                        height: 24
                                        radius: 12
                                        color: Design.hairline(Theme.dark)
                                        Text {
                                            anchors.centerIn: parent
                                            text: String.fromCharCode(65 + index)
                                            color: Theme.ink
                                            font.pixelSize: 11
                                            font.weight: Font.Bold
                                        }
                                    }
                                    Text {
                                        Layout.fillWidth: true
                                        text: modelData
                                        color: Theme.ink
                                        font.pixelSize: 14
                                        wrapMode: Text.WordWrap
                                        textFormat: Text.PlainText
                                    }
                                }
                            }
                        }

                        Text {
                            Layout.fillWidth: true
                            visible: !root.showRaw && detail.title === undefined && bank.count > 0
                            text: qsTr("Select a question to read its preserved record.")
                            color: Design.muted(Theme.dark)
                            font.pixelSize: 14
                            wrapMode: Text.WordWrap
                        }

                        Text {
                            Layout.fillWidth: true
                            visible: !root.showRaw && bank.count === 0
                            text: qsTr("Your workspace starts empty. Import a JSON, JSON Lines or CSV file to build your bank.")
                            color: Design.muted(Theme.dark)
                            font.pixelSize: 15
                            wrapMode: Text.WordWrap
                        }

                        Action {
                            visible: !root.showRaw && detail.title !== undefined
                            emphasized: false
                            text: qsTr("View original record")
                            onClicked: root.showRaw = true
                        }

                        Text {
                            Layout.fillWidth: true
                            visible: root.showRaw
                            text: qsTr("Original imported record")
                            color: Design.muted(Theme.dark)
                            font.pixelSize: 11
                            font.weight: Font.DemiBold
                            font.letterSpacing: 1.4
                        }

                        TextArea {
                            Layout.fillWidth: true
                            Layout.preferredHeight: 320
                            visible: root.showRaw
                            readOnly: true
                            wrapMode: TextEdit.WrapAnywhere
                            text: detail.record !== undefined ? JSON.stringify(detail.record, null, 2) : ""
                            color: Theme.ink
                            font.family: "monospace"
                            font.pixelSize: 12
                            selectByMouse: true
                            background: Rectangle {
                                radius: 14
                                color: Design.glass(Theme.dark)
                                border.width: 1
                                border.color: Design.hairline(Theme.dark)
                            }
                        }

                        Action {
                            visible: root.showRaw
                            emphasized: false
                            text: qsTr("Back to question")
                            onClicked: root.showRaw = false
                        }

                        Item { Layout.preferredHeight: 12 }
                    }
                }
            }
        }
    }

    Connections {
        target: bankFilter
        function onCountChanged() {
            if (list.currentIndex >= bankFilter.count)
                list.currentIndex = bankFilter.count - 1
            if (list.currentIndex < 0 && bankFilter.count > 0)
                list.currentIndex = 0
        }
    }
}
