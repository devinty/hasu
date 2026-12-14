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
    property string screenName: "dashboard"

    function greeting() {
        var hour = new Date().getHours()
        if (hour < 12) return qsTr("Good morning.")
        if (hour < 18) return qsTr("Good afternoon.")
        return qsTr("Good evening.")
    }

    function folderName() {
        var parts = workspace.path.split("/")
        return parts.length > 0 ? parts[parts.length - 1] : workspace.path
    }

    function analyticsValue(value) {
        if (!workspace.open)
            return "—"
        if (!analytics.loaded)
            return analytics.busy ? "…" : "—"
        return String(value)
    }

    function analyticsCaption(caption) {
        if (!workspace.open)
            return qsTr("Open a workspace to see analytics")
        if (analytics.busy && !analytics.loaded)
            return qsTr("Loading Kernel statistics…")
        if (analytics.error.length > 0 && !analytics.busy && !analytics.loaded)
            return qsTr("Statistics unavailable")
        if (!analytics.loaded)
            return qsTr("Loading Kernel statistics…")
        if (analytics.error.length > 0 && !analytics.busy)
            return qsTr("Refresh failed; previous values remain visible")
        return caption
    }

    ScrollView {
        anchors.fill: parent
        anchors.bottomMargin: 104
        objectName: "dashboardScroll"
        contentWidth: availableWidth
        clip: true
        ScrollBar.horizontal.policy: ScrollBar.AlwaysOff

        ColumnLayout {
            id: content
            width: Math.min(1180, parent.width - 64)
            x: (parent.width - width) / 2
            spacing: 18
            // Keep the last card clear of the floating navigation island.
            Layout.bottomMargin: 120
            opacity: 0
            transform: Translate { id: introShift; y: 16 }

            RowLayout {
                Layout.topMargin: 40
                Layout.fillWidth: true
                spacing: 16

                ColumnLayout {
                    Layout.fillWidth: true
                    spacing: 2
                    Text {
                        text: qsTr("DASHBOARD")
                        color: Design.muted(Theme.dark)
                        font.pixelSize: 11
                        font.weight: Font.DemiBold
                        font.letterSpacing: 1.6
                    }
                    Text {
                        text: root.greeting()
                        color: Theme.ink
                        font.pixelSize: 38
                        font.weight: Font.Bold
                        textFormat: Text.PlainText
                    }
                    Text {
                        Layout.fillWidth: true
                        text: workspace.open
                              ? qsTr("Your workspace is ready. Questions, results and analytics live in one local Kernel database.")
                              : qsTr("Choose a workspace folder to begin.")
                        color: Design.muted(Theme.dark)
                        font.pixelSize: 14
                        wrapMode: Text.WordWrap
                    }
                }

                Chip {
                    interactive: true
                    text: workspace.open ? root.folderName() : qsTr("No workspace")
                    tint: workspace.open ? Design.accentBlue(Theme.dark) : Design.warning(Theme.dark)
                    onTapped: app.firstRun ? nav.showRoot("onboarding") : nav.showRoot("settings")
                }
            }

            RowLayout {
                Layout.fillWidth: true
                spacing: 18

                Surface {
                    Layout.fillWidth: true
                    Layout.preferredHeight: 274

                    ColumnLayout {
                        anchors.fill: parent
                        spacing: 6

                        Text {
                            text: qsTr("YOUR STUDY SPACE")
                            color: Design.muted(Theme.dark)
                            font.pixelSize: 11
                            font.weight: Font.DemiBold
                            font.letterSpacing: 1.6
                        }
                        RowLayout {
                            spacing: 10
                            Text {
                                text: workspace.questionCount
                                color: Theme.ink
                                font.pixelSize: 62
                                font.weight: Font.Bold
                                textFormat: Text.PlainText
                            }
                            Text {
                                Layout.alignment: Qt.AlignBottom
                                Layout.bottomMargin: 12
                                text: qsTr("questions")
                                color: Design.muted(Theme.dark)
                                font.pixelSize: 16
                            }
                        }
                        Text {
                            Layout.fillWidth: true
                            text: workspace.lastResult.points !== undefined
                                  ? qsTr("Last result: %1 of %2 points · %3 correct")
                                        .arg(workspace.lastResult.points).arg(workspace.lastResult.maxPoints)
                                        .arg(workspace.lastResult.correct)
                                  : qsTr("No completed examination yet.")
                            color: Theme.ink
                            opacity: 0.72
                            font.pixelSize: 13
                            wrapMode: Text.WordWrap
                        }
                        Item { Layout.fillHeight: true }
                        RowLayout {
                            spacing: 10
                            Action {
                                objectName: "dashboardStart"
                                text: exam.active ? qsTr("Resume examination") : qsTr("Start practice")
                                enabled: workspace.questionCount > 0 || exam.active
                                onClicked: exam.active ? nav.push("exam")
                                                       : nav.push("examSetup")
                            }
                            Action {
                                objectName: "dashboardImport"
                                emphasized: false
                                text: qsTr("Import questions")
                                onClicked: nav.push("transfer")
                            }
                            Action {
                                emphasized: false
                                text: qsTr("New set")
                                onClicked: nav.push("setWizard")
                            }
                        }
                    }
                }

                Surface {
                    Layout.preferredWidth: 330
                    Layout.preferredHeight: 274

                    ColumnLayout {
                        anchors.fill: parent
                        spacing: 4

                        Text {
                            text: qsTr("ACCURACY")
                            color: Design.muted(Theme.dark)
                            font.pixelSize: 11
                            font.weight: Font.DemiBold
                            font.letterSpacing: 1.6
                        }
                        Item {
                            Layout.fillWidth: true
                            Layout.fillHeight: true
                            ProgressRing {
                                objectName: "dashboardAccuracyRing"
                                anchors.centerIn: parent
                                width: 164
                                height: 164
                                value: analytics.loaded && analytics.graded > 0 ? analytics.accuracy : 0
                                tint: Design.accentViolet(Theme.dark)
                                title: analytics.loaded && analytics.graded > 0
                                       ? Design.percent(analytics.accuracy)
                                       : analytics.busy && !analytics.loaded ? "…" : "—"
                                caption: root.analyticsCaption(analytics.loaded
                                         ? analytics.graded > 0
                                             ? qsTr("%1 graded").arg(analytics.graded)
                                             : qsTr("No graded answers")
                                         : qsTr("Waiting for Kernel analytics"))
                            }
                        }
                        Text {
                            objectName: "dashboardAnalyticsStatus"
                            Layout.fillWidth: true
                            visible: workspace.busy || !workspace.open || analytics.busy
                                     || !analytics.loaded || analytics.error.length > 0
                            text: workspace.busy ? qsTr("Opening workspace…")
                                 : !workspace.open ? qsTr("Open a workspace to load statistics.")
                                 : analytics.busy ? analytics.loaded
                                     ? qsTr("Refreshing Kernel analytics…")
                                     : qsTr("Loading Kernel analytics…")
                                 : analytics.error.length > 0 ? analytics.loaded
                                     ? qsTr("Refresh failed: %1").arg(analytics.error)
                                     : qsTr("Could not load analytics: %1").arg(analytics.error)
                                 : qsTr("Waiting for Kernel analytics…")
                            color: analytics.error.length > 0 && !analytics.busy
                                   ? Design.negative(Theme.dark) : Design.muted(Theme.dark)
                            font.pixelSize: 12
                            wrapMode: Text.WordWrap
                            maximumLineCount: 2
                            elide: Text.ElideRight
                        }
                    }
                }
            }

            RowLayout {
                Layout.fillWidth: true
                spacing: 12
                StatCard {
                    label: qsTr("Question bank")
                    value: workspace.busy ? "…" : workspace.open ? String(workspace.questionCount) : "—"
                    caption: workspace.busy ? qsTr("Opening workspace…")
                             : workspace.open ? root.folderName() : qsTr("Choose a workspace")
                }
                StatCard {
                    label: qsTr("Study sets")
                    value: !workspace.open ? "—" : sets.loaded ? String(sets.count) : sets.busy ? "…" : "—"
                    caption: !workspace.open ? qsTr("Open a workspace to see saved sets")
                             : sets.error.length > 0 ? qsTr("Saved sets unavailable")
                             : sets.loaded ? qsTr("Saved examination configurations")
                             : qsTr("Loading saved sets…")
                    tint: Design.accentViolet(Theme.dark)
                }
                StatCard {
                    label: qsTr("Mastered rows")
                    value: root.analyticsValue(analytics.mastered)
                    caption: root.analyticsCaption(qsTr("Two qualifying successes in a row"))
                    tint: Design.positive(Theme.dark)
                }
                StatCard {
                    label: qsTr("Retention")
                    value: root.analyticsValue(analytics.retentionGraded > 0
                                               ? Design.percent(analytics.retentionRate) : "—")
                    caption: root.analyticsCaption(analytics.retentionGraded > 0
                               ? qsTr("%1 spaced checks").arg(analytics.retentionGraded)
                               : qsTr("No spaced checks yet"))
                    tint: Design.warning(Theme.dark)
                }
            }

            Surface {
                Layout.fillWidth: true
                Layout.preferredHeight: 260

                ColumnLayout {
                    anchors.fill: parent
                    spacing: 8

                    RowLayout {
                        Layout.fillWidth: true
                        Text {
                            Layout.fillWidth: true
                            text: qsTr("Recent attempts")
                            color: Theme.ink
                            font.pixelSize: 20
                            font.weight: Font.DemiBold
                        }
                        Chip {
                            interactive: true
                            text: qsTr("View analytics")
                            tint: Design.accentBlue(Theme.dark)
                            onTapped: nav.showRoot("progress")
                        }
                    }

                    Text {
                        Layout.fillWidth: true
                        objectName: "dashboardHistoryStatus"
                        visible: history.busy || history.error.length > 0
                        text: history.error.length > 0 ? history.error
                              : history.loaded ? qsTr("Refreshing recent attempts…")
                              : qsTr("Loading recent attempts…")
                        color: history.error.length > 0 ? Design.negative(Theme.dark)
                                                       : Design.muted(Theme.dark)
                        font.pixelSize: 13
                        wrapMode: Text.WordWrap
                    }

                    Text {
                        Layout.fillWidth: true
                        visible: history.count === 0 && !history.busy && history.error.length === 0
                        text: !workspace.open ? qsTr("Open a workspace to see recent attempts.")
                              : history.loaded
                                  ? qsTr("Complete an examination and its result, section breakdown and review will appear here.")
                                  : qsTr("Recent attempts have not loaded yet.")
                        color: Design.muted(Theme.dark)
                        font.pixelSize: 14
                        wrapMode: Text.WordWrap
                    }

                    Repeater {
                        model: Math.min(3, history.count)
                        delegate: Rectangle {
                            id: attemptRow
                            required property int index
                            readonly property var entry: history.at(index)
                            objectName: "recentAttempt-" + index
                            activeFocusOnTab: true
                            Accessible.role: Accessible.Button
                            Accessible.name: qsTr("Review attempt %1 points, %2 of %3 correct")
                                             .arg(entry.result.points)
                                             .arg(entry.result.correct)
                                             .arg(entry.result.total)
                            Accessible.onPressAction: attemptRow.openReview()
                            Layout.fillWidth: true
                            height: 56
                            radius: 14
                            color: hover.hovered ? Design.hover(Theme.dark) : "transparent"
                            border.width: activeFocus ? 2 : 0
                            border.color: Design.accentBlue(Theme.dark)
                            Behavior on color {
                                ColorAnimation { duration: Theme.reducedMotion ? 0 : 130 }
                            }
                            function openReview() { nav.push("results", { review: entry }) }
                            Keys.onReturnPressed: openReview()
                            Keys.onSpacePressed: openReview()
                            HoverHandler { id: hover }
                            RowLayout {
                                anchors.fill: parent
                                anchors.leftMargin: 10
                                anchors.rightMargin: 10
                                spacing: 12
                                Text {
                                    Layout.preferredWidth: 170
                                    text: entry.when
                                    color: Design.muted(Theme.dark)
                                    font.pixelSize: 12
                                    elide: Text.ElideRight
                                }
                                Text {
                                    Layout.fillWidth: true
                                    text: entry.result.points + " / " + entry.result.maxPoints + " points · "
                                          + entry.result.correct + " of " + entry.result.total + " correct"
                                    color: Theme.ink
                                    font.pixelSize: 13
                                    elide: Text.ElideRight
                                }
                                Chip {
                                    text: entry.result.pending > 0
                                          ? qsTr("%1 pending").arg(entry.result.pending)
                                          : qsTr("Review")
                                    tint: entry.result.pending > 0 ? Design.warning(Theme.dark)
                                                                    : Design.accentBlue(Theme.dark)
                                }
                            }
                            TapHandler {
                                onTapped: {
                                    attemptRow.forceActiveFocus()
                                    attemptRow.openReview()
                                }
                            }
                        }
                    }
                }
            }

            Item { Layout.preferredHeight: 110 }
        }
    }

    ParallelAnimation {
        id: intro
        NumberAnimation {
            target: content
            property: "opacity"
            from: 0
            to: 1
            duration: Theme.reducedMotion ? 0 : 320
            easing.type: Easing.OutCubic
        }
        SpringAnimation {
            target: introShift
            property: "y"
            from: 16
            to: 0
            spring: 3.6
            damping: 0.42
            epsilon: 0.4
        }
    }

    Component.onCompleted: {
        if (Theme.reducedMotion) {
            content.opacity = 1
            introShift.y = 0
        } else {
            intro.start()
        }
    }
}
