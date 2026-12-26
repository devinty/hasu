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
    property string screenName: "settings"
    property bool workspaceChangePending: false

    Connections {
        target: workspace
        function onOpened() {
            if (!root.workspaceChangePending)
                return
            root.workspaceChangePending = false
            nav.notify(qsTr("Workspace opened."))
        }
        function onChanged() {
            if (root.workspaceChangePending && !workspace.busy
                    && !workspace.upgradeWarningRequired)
                root.workspaceChangePending = false
        }
    }

    FolderDialog {
        id: picker
        options: FolderDialog.DontUseNativeDialog
        objectName: "settingsWorkspaceFolderDialog"
        title: qsTr("Choose a workspace folder")
        currentFolder: workspace.directory
        onAccepted: {
            if (app.changeWorkspace(selectedFolder))
                root.workspaceChangePending = true
        }
    }

    ScrollView {
        objectName: "settingsScrollView"
        anchors.fill: parent
        anchors.bottomMargin: 104
        contentWidth: availableWidth
        clip: true
        ScrollBar.horizontal.policy: ScrollBar.AlwaysOff

        ColumnLayout {
            width: Math.min(1060, parent.width - 64)
            x: (parent.width - width) / 2
            spacing: 16
            Layout.bottomMargin: 120

            ColumnLayout {
                Layout.topMargin: 32
                Layout.fillWidth: true
                spacing: 2
                Text {
                    text: qsTr("SETTINGS")
                    color: Design.muted(Theme.dark)
                    font.pixelSize: 11
                    font.weight: Font.DemiBold
                    font.letterSpacing: 1.6
                }
                Text {
                    text: qsTr("Workspace and appearance")
                    color: Theme.ink
                    font.pixelSize: 32
                    font.weight: Font.Bold
                }
            }

            // Appearance
            Surface {
                Layout.fillWidth: true
                implicitHeight: 260

                ColumnLayout {
                    anchors.fill: parent
                    spacing: 12

                    Text {
                        text: qsTr("APPEARANCE")
                        color: Design.muted(Theme.dark)
                        font.pixelSize: 11
                        font.weight: Font.DemiBold
                        font.letterSpacing: 1.5
                    }

                    RowLayout {
                        Layout.fillWidth: true
                        spacing: 12
                        ColumnLayout {
                            Layout.fillWidth: true
                            spacing: 2
                            Text {
                                text: qsTr("Theme")
                                color: Theme.ink
                                font.pixelSize: 15
                                font.weight: Font.DemiBold
                            }
                            Text {
                                text: qsTr("Follow the desktop or pin a mode. Hasu uses its own calm dark and light palettes.")
                                color: Design.muted(Theme.dark)
                                font.pixelSize: 12
                                wrapMode: Text.WordWrap
                            }
                        }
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

                    Rectangle {
                        Layout.fillWidth: true
                        height: 1
                        color: Design.hairline(Theme.dark)
                    }

                    RowLayout {
                        Layout.fillWidth: true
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
                                Layout.fillWidth: true
                                text: qsTr("Ambient drift stops and springs resolve immediately. Navigation and focus remain fully usable.")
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

                    Text {
                        Layout.fillWidth: true
                        text: qsTr("Hasu respects your operating system's reduced-motion preference the first time it runs; you can override it here.")
                        color: Design.faint(Theme.dark)
                        font.pixelSize: 11
                        wrapMode: Text.WordWrap
                    }
                }
            }

            // Workspace
            Surface {
                Layout.fillWidth: true
                implicitHeight: 300

                ColumnLayout {
                    anchors.fill: parent
                    spacing: 12

                    RowLayout {
                        Layout.fillWidth: true
                        Text {
                            Layout.fillWidth: true
                            text: qsTr("WORKSPACE")
                            color: Design.muted(Theme.dark)
                            font.pixelSize: 11
                            font.weight: Font.DemiBold
                            font.letterSpacing: 1.5
                        }
                        Chip {
                            text: workspace.busy ? qsTr("Opening")
                                  : workspace.open ? qsTr("Open") : qsTr("Not open")
                            tint: workspace.open ? Design.positive(Theme.dark) : Design.warning(Theme.dark)
                        }
                    }

                    Text {
                        Layout.fillWidth: true
                        text: workspace.path.length > 0 ? workspace.path : qsTr("No workspace selected")
                        color: Theme.ink
                        font.pixelSize: 18
                        font.weight: Font.DemiBold
                        elide: Text.ElideLeft
                        textFormat: Text.PlainText
                    }

                    RowLayout {
                        Layout.fillWidth: true
                        spacing: 10
                        Action {
                            objectName: "chooseWorkspace"
                            text: qsTr("Change folder")
                            enabled: !exam.active && !exam.busy && !workspace.busy
                            onClicked: picker.open()
                        }
                        Action {
                            emphasized: false
                            text: qsTr("Refresh")
                            enabled: workspace.open && !exam.active && !workspace.busy
                            onClicked: {
                                app.refreshAll()
                                nav.notify(qsTr("Workspace refreshed."))
                            }
                        }
                        Item { Layout.fillWidth: true }
                        Chip {
                            text: qsTr("%1 questions").arg(workspace.questionCount)
                            tint: Design.accentBlue(Theme.dark)
                        }
                    }

                    Text {
                        Layout.fillWidth: true
                        visible: workspace.busy
                        text: qsTr("Opening workspace…")
                        color: Design.muted(Theme.dark)
                        font.pixelSize: 12
                    }

                    RowLayout {
                        objectName: "workspaceErrorState"
                        Layout.fillWidth: true
                        visible: workspace.error.length > 0 && !workspace.busy
                        spacing: 10

                        Text {
                            objectName: "workspaceError"
                            Layout.fillWidth: true
                            text: workspace.error
                            color: Design.negative(Theme.dark)
                            font.pixelSize: 13
                            wrapMode: Text.WordWrap
                            textFormat: Text.PlainText
                        }
                        Action {
                            objectName: "dismissWorkspaceError"
                            emphasized: false
                            text: qsTr("Dismiss")
                            onClicked: workspace.clearError()
                        }
                    }

                    Text {
                        Layout.fillWidth: true
                        visible: exam.active
                        text: qsTr("Finish or leave the current examination before changing workspaces.")
                        color: Design.warning(Theme.dark)
                        font.pixelSize: 12
                        wrapMode: Text.WordWrap
                    }

                    Rectangle {
                        Layout.fillWidth: true
                        height: 1
                        color: Design.hairline(Theme.dark)
                    }

                    Text {
                        Layout.fillWidth: true
                        text: qsTr("Kernel opens study.sqlite3 inside this folder. Questions, results and schedules stay local; Desktop never copies the database.")
                        color: Design.muted(Theme.dark)
                        font.pixelSize: 12
                        wrapMode: Text.WordWrap
                    }
                }
            }

            RowLayout {
                Layout.fillWidth: true
                spacing: 16

                Surface {
                    Layout.fillWidth: true
                    Layout.preferredHeight: 240

                    ColumnLayout {
                        anchors.fill: parent
                        spacing: 8
                        Text {
                            text: qsTr("SETUP")
                            color: Design.muted(Theme.dark)
                            font.pixelSize: 11
                            font.weight: Font.DemiBold
                            font.letterSpacing: 1.5
                        }
                        Text {
                            Layout.fillWidth: true
                            text: qsTr("Run the welcome flow again to revisit local-first privacy, workspace choice and appearance.")
                            color: Design.muted(Theme.dark)
                            font.pixelSize: 12
                            wrapMode: Text.WordWrap
                        }
                        Item { Layout.fillHeight: true }
                        Action {
                            objectName: "rerunOnboarding"
                            emphasized: false
                            text: qsTr("Show welcome flow")
                            onClicked: app.resetOnboarding()
                        }
                    }
                }

                Surface {
                    Layout.fillWidth: true
                    Layout.preferredHeight: 240

                    ColumnLayout {
                        anchors.fill: parent
                        spacing: 6
                        Text {
                            text: qsTr("ABOUT")
                            color: Design.muted(Theme.dark)
                            font.pixelSize: 11
                            font.weight: Font.DemiBold
                            font.letterSpacing: 1.5
                        }
                        Text {
                            text: "Hasu " + app.version
                            color: Theme.ink
                            font.pixelSize: 22
                            font.weight: Font.Bold
                        }
                        Text {
                            Layout.fillWidth: true
                            text: qsTr("Kernel %1 · ABI %2").arg(workspace.kernelVersion).arg(workspace.abiVersion)
                            color: Design.muted(Theme.dark)
                            font.pixelSize: 12
                            wrapMode: Text.WordWrap
                        }
                        Text {
                            Layout.fillWidth: true
                            text: qsTr("Presentation and navigation by Desktop. Study logic, persistence and analytics by Kernel. Motion supplies the animation toolkit.")
                            color: Design.faint(Theme.dark)
                            font.pixelSize: 11
                            wrapMode: Text.WordWrap
                        }
                        Item { Layout.fillHeight: true }
                        Text {
                            Layout.fillWidth: true
                            text: qsTr("No account, no network calls, no bundled question banks.")
                            color: Design.faint(Theme.dark)
                            font.pixelSize: 11
                            wrapMode: Text.WordWrap
                        }
                    }
                }

                // Updates
                Surface {
                    Layout.fillWidth: true
                    Layout.preferredHeight: 300

                    ColumnLayout {
                        anchors.fill: parent
                        spacing: 6
                        Text {
                            text: qsTr("UPDATES")
                            color: Design.muted(Theme.dark)
                            font.pixelSize: 11
                            font.weight: Font.DemiBold
                            font.letterSpacing: 1.5
                        }
                        Text {
                            Layout.fillWidth: true
                            text: qsTr("Check for updates on Stable and Git channels")
                            color: Design.muted(Theme.dark)
                            font.pixelSize: 12
                            wrapMode: Text.WordWrap
                        }
                        RowLayout {
                            Layout.fillWidth: true
                            spacing: 16

                            // Channel selector
                            Toggle {
                                objectName: "channelStable"
                                checked: true
                                // text removed - label handled via layout and accessibleName
                                onToggled: {
                                    updateService.channel = UpdateService.Channel.Stable
                                    updateService.checkForUpdates()
                                }
                                accessibleName: qsTr("Stable channel")
                            }
                            Toggle {
                                objectName: "channelGit"
                                // text removed - label handled via layout and accessibleName
                                onToggled: {
                                    updateService.channel = UpdateService.Channel.Git
                                    updateService.checkForUpdates()
                                }
                                accessibleName: qsTr("Git channel")
                            }
                            Item { Layout.fillWidth: true }
                        }
                        RowLayout {
                            Layout.fillWidth: true
                            spacing: 16

                            // Version display
                            Text {
                                text: qsTr("Current version:") + " " + app.version
                                color: Design.muted(Theme.dark)
                                font.pixelSize: 12
                            }
                            Text {
                                id: availableVersionText
                                text: updateService.updateAvailable ? qsTr("Available: ") + updateService.availableVersion : qsTr("No update available")
                                color: updateService.updateAvailable ? Design.positive(Theme.dark) : Design.muted(Theme.dark)
                                font.pixelSize: 12
                                visible: updateService.updateAvailable
                            }
                        }
                        RowLayout {
                            Layout.fillWidth: true
                            spacing: 16

                            // Build SHA
                            Text {
                                text: qsTr("Build SHA:") + " " + updateService.currentShortSha
                                color: Design.muted(Theme.dark)
                                font.pixelSize: 12
                            }
                            Text {
                                text: updateService.availableShortSha
                                color: updateService.updateAvailable ? Design.positive(Theme.dark) : Design.muted(Theme.dark)
                                font.pixelSize: 12
                                visible: updateService.updateAvailable
                            }
                        }
                        RowLayout {
                            Layout.fillWidth: true
                            spacing: 16

                            // Release date
                            Text {
                                text: qsTr("Release date:") + " " + updateService.availableBuildTimestamp
                                color: Design.muted(Theme.dark)
                                font.pixelSize: 12
                            }
                            Text {
                                text: updateService.availableBuildTimestamp
                                color: updateService.updateAvailable ? Design.positive(Theme.dark) : Design.muted(Theme.dark)
                                font.pixelSize: 12
                                visible: updateService.updateAvailable
                            }
                        }
                        RowLayout {
                            Layout.fillWidth: true
                            spacing: 16

                            // Release notes preview
                            Text {
                                text: qsTr("Release notes:") + " " + (updateService.availableReleaseNotes.length > 60 ? updateService.availableReleaseNotes.left(60) + "..." : updateService.availableReleaseNotes)
                                color: Design.muted(Theme.dark)
                                font.pixelSize: 12
                                wrapMode: Text.WordWrap
                                visible: updateService.availableReleaseNotes.length > 0
                            }
                        }

                        // Action buttons
                        RowLayout {
                            Layout.fillWidth: true
                            spacing: 8

                            Button {
                                text: qsTr("Check for updates")
                                enabled: updateService.state !== UpdateService.State.Checking && updateService.state !== UpdateService.State.Downloading
                                onClicked: updateService.checkForUpdates()
                                // Hasu style: primary action
                                // accent color applied via theme
                            }
                            Button {
                                id: downloadButton
                                text: qsTr("Download update")
                                enabled: updateService.state === UpdateService.State.UpdateAvailable && updateService.channel === UpdateService.Channel.Stable
                                onClicked: updateService.downloadUpdate()
                                // Hasu style
                            }
                            Button {
                                id: cancelButton
                                text: qsTr("Cancel")
                                enabled: updateService.state === UpdateService.State.Downloading || updateService.state === UpdateService.State.Checking
                                onClicked: updateService.cancelUpdate()
                                // Hasu style
                            }
                        }

                        // Compatibility status
                        Text {
                            id: compatibilityStatus
                            text: updateService.state === UpdateService.State.Verifying ? qsTr("Verifying compatibility...") :
                                   updateService.state === UpdateService.State.ReadyToInstall ? qsTr("Ready to install") : qsTr("")
                            color: Design.muted(Theme.dark)
                            font.pixelSize: 11
                            visible: updateService.state in [UpdateService.State.Verifying, UpdateService.State.ReadyToInstall]
                        }
                    }
                }
            }

            Item { Layout.preferredHeight: 110 }
        }
    }
}
