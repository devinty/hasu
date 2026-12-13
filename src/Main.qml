import QtQuick
import QtQuick.Controls
import QtQuick.Layouts
import QtQuick.Dialogs
import Hasu.Motion 1.0

ApplicationWindow {
    id: window
    width: 850
    height: 660
    minimumWidth: 420
    minimumHeight: 490
    visible: true
    title: qsTr("Hasu")
    color: Theme.canvas
    property bool appearance: false
    property var picked: []
    readonly property bool running: study.question.prompt !== undefined

    FolderDialog {
        id: workspacePicker
        title: qsTr("Choose workspace folder")
        currentFolder: study.workspaceDirectory
        onAccepted: study.openWorkspace(selectedFolder)
    }

    FileDialog {
        id: importer
        title: qsTr("Import your questions")
        nameFilters: [qsTr("Question files (*.json *.jsonl *.csv)"), qsTr("All files (*)")]
        onAccepted: study.importFile(selectedFile)
    }

    component Ink : Label {
        color: Theme.ink
        wrapMode: Text.Wrap
    }

    ScrollView {
        anchors.fill: parent
        anchors.bottomMargin: 94
        contentWidth: availableWidth
        clip: true
        ColumnLayout {
            width: Math.min(parent.width - 48, 680)
            x: (parent.width - width) / 2
            spacing: 24

            Ink {
                Layout.topMargin: 44
                text: qsTr("Hasu")
                font.pixelSize: 54
                font.bold: true
            }

            Surface {
                Layout.fillWidth: true
                ColumnLayout {
                    width: parent.width
                    spacing: 14

                    Ink {
                        Layout.fillWidth: true
                        font.pixelSize: 28
                        font.bold: true
                        text: window.appearance ? qsTr("Appearance")
                              : window.running ? qsTr("Examination")
                              : study.result.points !== undefined ? qsTr("Results")
                              : study.questionCount ? qsTr("Study workspace") : qsTr("Open your first question bank")
                    }
                    Ink {
                        Layout.fillWidth: true
                        visible: !window.appearance && !window.running
                        text: study.result.points !== undefined
                              ? qsTr("%1 of %2 points · %3 correct · %4 pending").arg(study.result.points)
                                  .arg(study.result.maxPoints).arg(study.result.correct).arg(study.result.pending)
                              : study.questionCount ? qsTr("%n imported question(s).", "", study.questionCount)
                              : qsTr("Import a question JSON, JSON Lines or CSV file to begin. Questions and results are saved in your workspace folder.")
                    }
                    Action {
                        visible: !window.appearance && !window.running
                        text: qsTr("Choose workspace folder")
                        onClicked: workspacePicker.open()
                    }
                    Action {
                        visible: !window.appearance && !window.running
                        enabled: study.workspaceDirectory.toString().length > 0
                        text: qsTr("Import questions")
                        onClicked: importer.open()
                    }
                    Action {
                        visible: !window.appearance && !window.running && study.questionCount > 0
                        objectName: "startExamination"
                        text: qsTr("Start examination")
                        onClicked: {
                            answer.clear()
                            window.picked = []
                            study.start()
                        }
                    }
                    Ink {
                        Layout.fillWidth: true
                        visible: !window.appearance && window.running && text.length > 0
                        text: study.question.scenario ?? ""
                    }
                    Ink {
                        Layout.fillWidth: true
                        visible: !window.appearance && window.running
                        text: study.question.prompt ?? ""
                        font.pixelSize: 21
                    }
                    Repeater {
                        model: !window.appearance && window.running ? study.question.choices : []
                        delegate: CheckBox {
                            required property int index
                            required property string modelData
                            objectName: "option-" + index
                            Layout.fillWidth: true
                            text: modelData
                            checked: window.picked.includes(index)
                            onClicked: {
                                if (!study.question.multiple)
                                    window.picked = checked ? [index] : []
                                else
                                    window.picked = checked ? window.picked.concat(index)
                                                            : window.picked.filter(value => value !== index)
                            }
                            contentItem: Ink {
                                text: parent.text
                                leftPadding: parent.indicator.width + parent.spacing
                                verticalAlignment: Text.AlignVCenter
                            }
                        }
                    }
                    TextField {
                        id: answer
                        Layout.fillWidth: true
                        visible: !window.appearance && window.running && !study.question.choices.length
                        placeholderText: qsTr("Your answer")
                        Accessible.name: placeholderText
                    }
                    Action {
                        visible: !window.appearance && window.running
                        objectName: "submitExamination"
                        text: qsTr("Submit examination")
                        onClicked: study.complete(study.question.choices.length ? window.picked
                                                                                : answer.text.length ? [answer.text] : [])
                    }
                    Action {
                        visible: window.appearance
                        text: Theme.dark ? qsTr("Use light theme") : qsTr("Use dark theme")
                        onClicked: Theme.dark = !Theme.dark
                    }
                    Switch {
                        visible: window.appearance
                        text: qsTr("Reduce motion")
                        checked: Theme.reducedMotion
                        onToggled: Theme.reducedMotion = checked
                        contentItem: Ink {
                            text: parent.text
                            leftPadding: parent.indicator.width + parent.spacing
                            verticalAlignment: Text.AlignVCenter
                        }
                    }
                    Ink {
                        Layout.fillWidth: true
                        visible: study.error.length > 0
                        text: study.error
                        Accessible.role: Accessible.AlertMessage
                    }
                }
            }
        }
    }

    Surface {
        padding: Theme.unit
        anchors.horizontalCenter: parent.horizontalCenter
        anchors.bottom: parent.bottom
        anchors.bottomMargin: 20
        RowLayout {
            Action {
                text: qsTr("Study")
                emphasized: !window.appearance
                onClicked: window.appearance = false
            }
            Action {
                text: qsTr("Appearance")
                emphasized: window.appearance
                onClicked: window.appearance = true
            }
        }
    }
}
