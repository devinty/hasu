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
            nav.notify(result.ok ? qsTr("Exam profile imported.") : result.error)
        }
    }

    FileDialog {
        id: profileDialog
        options: FileDialog.DontUseNativeDialog
        objectName: "studySetImportDialog"
        title: qsTr("Import an exam profile")
        nameFilters: [qsTr("Exam profiles (*.json)"), qsTr("All files (*)")]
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
                    text: qsTr("STUDY LIBRARY")
                    color: Design.muted(Theme.dark)
                    font.pixelSize: 11
                    font.weight: Font.DemiBold
                    font.letterSpacing: 1.6
                }
                RowLayout {
                    spacing: 10
                    Text {
                        text: qsTr("Study library")
                        color: Theme.ink
                        font.pixelSize: 34
                        font.weight: Font.Bold
                    }
                    Chip {
                        text: areaTabs.currentIndex === 0
                              ? qsTr("%1 collections").arg(collections.count)
                              : qsTr("%1 profiles").arg(sets.count)
                        tint: Design.accentViolet(Theme.dark)
                    }
                }
            }

            Item { Layout.fillWidth: true }

            Action {
                objectName: "importStudySet"
                emphasized: false
                text: qsTr("Import profile")
                visible: areaTabs.currentIndex === 1
                enabled: !sets.busy && workspace.open
                onClicked: profileDialog.open()
            }
            Action {
                objectName: "newSet"
                text: qsTr("New exam profile")
                visible: areaTabs.currentIndex === 1
                enabled: workspace.open && !workspace.busy && !sets.busy
                onClicked: nav.push("setWizard")
            }
        }

        Text {
            Layout.fillWidth: true
            text: qsTr("Question collections preserve selected bank rows in order for exact-row practice. Exam profiles save selection and marking rules for Kernel-driven examinations.")
            color: Design.muted(Theme.dark)
            font.pixelSize: 14
            wrapMode: Text.WordWrap
        }

        RowLayout {
            id: areaTabs
            objectName: "studyLibraryTabs"
            property int currentIndex: 0
            Layout.fillWidth: true
            spacing: 8
            Accessible.role: Accessible.PageTabList
            Action {
                objectName: "questionCollectionsTab"
                Layout.fillWidth: true
                text: qsTr("Question collections")
                emphasized: areaTabs.currentIndex === 0
                Accessible.role: Accessible.PageTab
                Accessible.name: text
                Accessible.checked: areaTabs.currentIndex === 0
                onClicked: areaTabs.currentIndex = 0
            }
            Action {
                objectName: "examProfilesTab"
                Layout.fillWidth: true
                text: qsTr("Exam profiles")
                emphasized: areaTabs.currentIndex === 1
                Accessible.role: Accessible.PageTab
                Accessible.name: text
                Accessible.checked: areaTabs.currentIndex === 1
                onClicked: areaTabs.currentIndex = 1
            }
        }

        StackLayout {
            objectName: "studyLibraryContent"
            Layout.fillWidth: true
            Layout.fillHeight: true
            currentIndex: areaTabs.currentIndex

            StudyCollectionsPane {
                nav: root.nav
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
                }

                ColumnLayout {
                    objectName: "setsEmptyState"
                    anchors.centerIn: parent
                    width: Math.min(parent.width - 48, 540)
                    spacing: 12
                    visible: workspace.open && sets.loaded && sets.count === 0
                             && !sets.busy && sets.error.length === 0

                    Text {
                        Layout.fillWidth: true
                        text: qsTr("Give a good session a repeatable shape.")
                        color: Theme.ink
                        font.pixelSize: 21
                        font.weight: Font.DemiBold
                        horizontalAlignment: Text.AlignHCenter
                        wrapMode: Text.WordWrap
                    }
                    Text {
                        Layout.fillWidth: true
                        text: qsTr("Profiles save exam selection, response types and marking rules. Curated question rows belong in Question collections.")
                        color: Design.muted(Theme.dark)
                        font.pixelSize: 14
                        horizontalAlignment: Text.AlignHCenter
                        wrapMode: Text.WordWrap
                    }
                    Action {
                        objectName: "createFirstSet"
                        Layout.alignment: Qt.AlignHCenter
                        text: qsTr("Create your first set")
                        enabled: !workspace.busy && !sets.busy
                        onClicked: nav.push("setWizard")
                    }
                }

                ColumnLayout {
                    anchors.centerIn: parent
                    width: parent.width - 48
                    spacing: 12
                    visible: !workspace.open

                    Text {
                        Layout.fillWidth: true
                        text: qsTr("Open a workspace to view saved exam profiles.")
                        color: Design.muted(Theme.dark)
                        font.pixelSize: 15
                        horizontalAlignment: Text.AlignHCenter
                        wrapMode: Text.WordWrap
                    }
                    Action {
                        objectName: "setsChooseWorkspace"
                        Layout.alignment: Qt.AlignHCenter
                        text: qsTr("Choose workspace")
                        onClicked: nav.showRoot("settings")
                    }
                }

                Text {
                    anchors.centerIn: parent
                    width: parent.width - 80
                    visible: workspace.open && sets.count === 0
                             && (sets.busy || !sets.loaded && sets.error.length === 0)
                    text: sets.loaded ? qsTr("Updating saved study sets…")
                                      : qsTr("Loading saved study sets…")
                    color: Design.muted(Theme.dark)
                    font.pixelSize: 15
                    horizontalAlignment: Text.AlignHCenter
                }
            }
        }

        RowLayout {
            Layout.fillWidth: true
            visible: areaTabs.currentIndex === 1 && sets.error.length > 0
            Text {
                objectName: "setsError"
                Layout.fillWidth: true
                text: sets.error
                color: Design.negative(Theme.dark)
                font.pixelSize: 13
                wrapMode: Text.WordWrap
                textFormat: Text.PlainText
            }
            Action {
                objectName: "setsRetry"
                emphasized: false
                text: qsTr("Retry")
                enabled: !sets.busy && workspace.open
                onClicked: sets.reload()
            }
        }
    }
}
