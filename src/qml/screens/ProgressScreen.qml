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
    property string screenName: "progress"

    ScrollView {
        anchors.fill: parent
        anchors.bottomMargin: 104
        contentWidth: availableWidth
        clip: true
        ScrollBar.horizontal.policy: ScrollBar.AlwaysOff

        ColumnLayout {
            width: Math.min(1160, parent.width - 64)
            x: (parent.width - width) / 2
            spacing: 18
            Layout.bottomMargin: 120

            RowLayout {
                Layout.topMargin: 32
                Layout.fillWidth: true
                spacing: 14

                ColumnLayout {
                    spacing: 2
                    Text {
                        text: qsTr("LEARNING ANALYTICS")
                        color: Design.muted(Theme.dark)
                        font.pixelSize: 11
                        font.weight: Font.DemiBold
                        font.letterSpacing: 1.6
                    }
                    RowLayout {
                        spacing: 10
                        Text {
                            text: qsTr("How learning is going")
                            color: Theme.ink
                            font.pixelSize: 32
                            font.weight: Font.Bold
                        }
                        Chip {
                            text: analytics.busy ? qsTr("Kernel computing…")
                                                 : qsTr("%1 graded answers").arg(analytics.graded)
                            tint: Design.accentViolet(Theme.dark)
                        }
                    }
                }

                Item { Layout.fillWidth: true }

                Action {
                    emphasized: false
                    text: qsTr("Refresh")
                    enabled: !analytics.busy
                    onClicked: {
                        analytics.load()
                        history.load()
                    }
                }
                Action {
                    text: qsTr("Start practice")
                    enabled: bank.count > 0
                    onClicked: nav.push("examSetup")
                }
            }

            Text {
                Layout.fillWidth: true
                text: qsTr("Every number below is computed by Kernel from completed attempts and spaced-review evidence. Desktop only formats percentages and bins.")
                color: Design.muted(Theme.dark)
                font.pixelSize: 13
                wrapMode: Text.WordWrap
            }

            Text {
                objectName: "progressAnalyticsState"
                Layout.fillWidth: true
                visible: workspace.busy || !workspace.open || analytics.busy
                         || !analytics.loaded || analytics.error.length > 0
                text: workspace.busy ? qsTr("Opening workspace…")
                      : !workspace.open ? qsTr("Open a workspace to see learning analytics.")
                      : analytics.busy ? analytics.loaded ? qsTr("Refreshing Kernel analytics…")
                                                         : qsTr("Loading Kernel analytics…")
                      : analytics.error.length > 0 ? analytics.loaded
                          ? qsTr("Refresh failed: %1").arg(analytics.error)
                          : qsTr("Could not load analytics: %1").arg(analytics.error)
                      : qsTr("Waiting for Kernel analytics…")
                color: analytics.error.length > 0 && !analytics.busy
                       ? Design.negative(Theme.dark) : Design.muted(Theme.dark)
                font.pixelSize: 12
                wrapMode: Text.WordWrap
            }

            RowLayout {
                Layout.fillWidth: true
                spacing: 18

                Surface {
                    Layout.fillWidth: true
                    Layout.preferredHeight: 240
                    ColumnLayout {
                        anchors.fill: parent
                        spacing: 4
                        Text {
                            text: qsTr("ACCURACY")
                            color: Design.muted(Theme.dark)
                            font.pixelSize: 11
                            font.weight: Font.DemiBold
                            font.letterSpacing: 1.5
                        }
                        Item {
                            Layout.fillWidth: true
                            Layout.fillHeight: true
                            ProgressRing {
                                anchors.centerIn: parent
                                width: 158
                                height: 158
                                value: analytics.loaded && analytics.graded > 0 ? analytics.accuracy : 0
                                tint: Design.accentBlue(Theme.dark)
                                title: analytics.loaded && analytics.graded > 0
                                       ? Design.percent(analytics.accuracy)
                                       : analytics.busy && !analytics.loaded ? "…" : "—"
                                caption: !workspace.open ? qsTr("Open a workspace")
                                         : !analytics.loaded ? qsTr("Loading Kernel statistics…")
                                         : analytics.graded > 0
                                             ? qsTr("%1 graded · %2 rows seen").arg(analytics.graded).arg(analytics.attemptedRows)
                                             : qsTr("No graded answers yet")
                            }
                        }
                    }
                }

                Surface {
                    Layout.fillWidth: true
                    Layout.preferredHeight: 240
                    ColumnLayout {
                        anchors.fill: parent
                        spacing: 4
                        Text {
                            text: qsTr("RETENTION")
                            color: Design.muted(Theme.dark)
                            font.pixelSize: 11
                            font.weight: Font.DemiBold
                            font.letterSpacing: 1.5
                        }
                        Item {
                            Layout.fillWidth: true
                            Layout.fillHeight: true
                            ProgressRing {
                                anchors.centerIn: parent
                                width: 158
                                height: 158
                                value: analytics.loaded && analytics.retentionGraded > 0
                                       ? analytics.retentionRate : 0
                                tint: Design.accentViolet(Theme.dark)
                                title: analytics.loaded && analytics.retentionGraded > 0
                                       ? Design.percent(analytics.retentionRate)
                                       : analytics.busy && !analytics.loaded ? "…" : "—"
                                caption: !workspace.open ? qsTr("Open a workspace")
                                         : !analytics.loaded ? qsTr("Loading Kernel statistics…")
                                         : analytics.retentionGraded > 0
                                             ? qsTr("%1 spaced checks").arg(analytics.retentionGraded)
                                             : qsTr("Needs answers 24h apart")
                            }
                        }
                    }
                }

                Surface {
                    Layout.fillWidth: true
                    Layout.preferredHeight: 240
                    ColumnLayout {
                        anchors.fill: parent
                        spacing: 8
                        Text {
                            text: qsTr("EVIDENCE")
                            color: Design.muted(Theme.dark)
                            font.pixelSize: 11
                            font.weight: Font.DemiBold
                            font.letterSpacing: 1.5
                        }
                        ColumnLayout {
                            Layout.fillWidth: true
                            spacing: 0
                            Text {
                                text: String(analytics.mastered)
                                color: Design.positive(Theme.dark)
                                font.pixelSize: 32
                                font.weight: Font.Bold
                            }
                            Text {
                                text: qsTr("Mastered rows")
                                color: Theme.ink
                                font.pixelSize: 13
                                font.weight: Font.DemiBold
                            }
                            Text {
                                Layout.fillWidth: true
                                text: qsTr("Two qualifying successes in a row")
                                color: Design.muted(Theme.dark)
                                font.pixelSize: 11
                                wrapMode: Text.WordWrap
                            }
                        }
                        ColumnLayout {
                            Layout.fillWidth: true
                            spacing: 0
                            Text {
                                text: String(analytics.attemptedRows)
                                color: Design.accentBlue(Theme.dark)
                                font.pixelSize: 32
                                font.weight: Font.Bold
                            }
                            Text {
                                text: qsTr("Attempted rows")
                                color: Theme.ink
                                font.pixelSize: 13
                                font.weight: Font.DemiBold
                            }
                            Text {
                                Layout.fillWidth: true
                                text: qsTr("Distinct questions answered")
                                color: Design.muted(Theme.dark)
                                font.pixelSize: 11
                                wrapMode: Text.WordWrap
                            }
                        }
                        Item { Layout.fillHeight: true }
                    }
                }
            }

            RowLayout {
                Layout.fillWidth: true
                spacing: 18

                Surface {
                    Layout.fillWidth: true
                    Layout.preferredHeight: 280

                    ColumnLayout {
                        anchors.fill: parent
                        spacing: 10
                        Text {
                            text: qsTr("CONFIDENCE CALIBRATION")
                            color: Design.muted(Theme.dark)
                            font.pixelSize: 11
                            font.weight: Font.DemiBold
                            font.letterSpacing: 1.5
                        }
                        Text {
                            Layout.fillWidth: true
                            text: qsTr("How often answers marked with each confidence level were correct. Confidence never changes marks.")
                            color: Design.muted(Theme.dark)
                            font.pixelSize: 12
                            wrapMode: Text.WordWrap
                        }
                        Text {
                            Layout.fillWidth: true
                            visible: analytics.confidence.length === 0
                            text: qsTr("No confidence evidence yet. Mark optional confidence during an examination to build this view.")
                            color: Design.faint(Theme.dark)
                            font.pixelSize: 13
                            wrapMode: Text.WordWrap
                        }
                        Repeater {
                            model: analytics.confidence
                            delegate: ColumnLayout {
                                required property var modelData
                                Layout.fillWidth: true
                                spacing: 4
                                RowLayout {
                                    Layout.fillWidth: true
                                    Text {
                                        Layout.fillWidth: true
                                        text: modelData.name
                                        color: Theme.ink
                                        font.pixelSize: 14
                                        font.weight: Font.DemiBold
                                    }
                                    Text {
                                        text: modelData.graded > 0
                                              ? Design.percent(modelData.accuracy) + " · " + modelData.graded + qsTr(" graded")
                                              : qsTr("No graded answers")
                                        color: Design.muted(Theme.dark)
                                        font.pixelSize: 12
                                    }
                                }
                                Rectangle {
                                    Layout.fillWidth: true
                                    height: 8
                                    radius: 4
                                    color: Design.hairline(Theme.dark)
                                    Rectangle {
                                        width: parent.width * Math.max(0, Math.min(1, modelData.accuracy))
                                        height: parent.height
                                        radius: 4
                                        color: modelData.name === "Certain" ? Design.positive(Theme.dark)
                                                                             : modelData.name === "Unsure" ? Design.warning(Theme.dark)
                                                                                                           : Design.negative(Theme.dark)
                                        Behavior on width {
                                            enabled: !Theme.reducedMotion
                                            NumberAnimation { duration: 260; easing.type: Easing.OutCubic }
                                        }
                                    }
                                }
                            }
                        }
                        Item { Layout.fillHeight: true }
                    }
                }

                Surface {
                    Layout.preferredWidth: 360
                    Layout.preferredHeight: 280

                    ColumnLayout {
                        anchors.fill: parent
                        spacing: 8
                        Text {
                            text: qsTr("WHAT KERNEL COUNTS")
                            color: Design.muted(Theme.dark)
                            font.pixelSize: 11
                            font.weight: Font.DemiBold
                            font.letterSpacing: 1.5
                        }
                        Repeater {
                            model: [
                                { title: "Graded answers", body: "Correct and wrong responses across completed attempts. Descriptive answers stay pending." },
                                { title: "Mastered rows", body: "Questions with at least two qualifying consecutive successes." },
                                { title: "Retention", body: "Repeated answers to the same row at least 24 hours apart." }
                            ]
                            delegate: ColumnLayout {
                                required property var modelData
                                Layout.fillWidth: true
                                spacing: 1
                                Text {
                                    Layout.fillWidth: true
                                    text: modelData.title
                                    color: Theme.ink
                                    font.pixelSize: 13
                                    font.weight: Font.DemiBold
                                }
                                Text {
                                    Layout.fillWidth: true
                                    text: modelData.body
                                    color: Design.muted(Theme.dark)
                                    font.pixelSize: 12
                                    wrapMode: Text.WordWrap
                                }
                            }
                        }
                        Item { Layout.fillHeight: true }
                        Text {
                            Layout.fillWidth: true
                            text: qsTr("Desktop does not recompute these policies.")
                            color: Design.faint(Theme.dark)
                            font.pixelSize: 11
                            wrapMode: Text.WordWrap
                        }
                    }
                }
            }

            Surface {
                Layout.fillWidth: true
                implicitHeight: Math.max(220, 86 + Math.min(6, history.count) * 58)

                ColumnLayout {
                    anchors.fill: parent
                    spacing: 8

                    RowLayout {
                        Layout.fillWidth: true
                        Text {
                            Layout.fillWidth: true
                            text: qsTr("Completed attempts")
                            color: Theme.ink
                            font.pixelSize: 20
                            font.weight: Font.DemiBold
                        }
                        Chip {
                            text: qsTr("%1 recorded").arg(history.count)
                            tint: Design.muted(Theme.dark)
                        }
                    }

                    Text {
                        Layout.fillWidth: true
                        objectName: "historyState"
                        visible: history.busy || history.error.length > 0
                        text: history.error.length > 0 ? history.error
                              : history.loaded ? qsTr("Refreshing recorded attempts…")
                              : qsTr("Loading recorded attempts…")
                        color: history.error.length > 0 && !history.busy
                               ? Design.negative(Theme.dark) : Design.muted(Theme.dark)
                        font.pixelSize: 13
                        wrapMode: Text.WordWrap
                    }

                    Text {
                        Layout.fillWidth: true
                        objectName: "historyEmptyState"
                        visible: history.count === 0 && !history.busy && history.error.length === 0
                        text: !workspace.open ? qsTr("Open a workspace to see attempts.")
                              : history.loaded
                                  ? qsTr("Attempts appear here after Kernel records a completed examination.")
                                  : qsTr("Recorded attempts have not loaded yet.")
                        color: Design.muted(Theme.dark)
                        font.pixelSize: 13
                        wrapMode: Text.WordWrap
                    }

                    Repeater {
                        model: Math.min(6, history.count)
                        delegate: Rectangle {
                            id: attemptRow
                            required property int index
                            readonly property var entry: history.at(index)
                            objectName: "historyAttempt-" + index
                            activeFocusOnTab: true
                            Accessible.role: Accessible.Button
                            Accessible.name: qsTr("Review attempt %1 points, %2 of %3 correct")
                                             .arg(entry.result.points)
                                             .arg(entry.result.correct)
                                             .arg(entry.result.total)
                            Accessible.onPressAction: attemptRow.openReview()
                            Layout.fillWidth: true
                            height: 52
                            radius: 12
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
                                    Layout.preferredWidth: 150
                                    text: attemptRow.entry.when
                                    color: Design.muted(Theme.dark)
                                    font.pixelSize: 12
                                    elide: Text.ElideRight
                                }
                                Rectangle {
                                    Layout.fillWidth: true
                                    height: 8
                                    radius: 4
                                    color: Design.hairline(Theme.dark)
                                    Rectangle {
                                        width: parent.width * (attemptRow.entry.result.maxPoints > 0
                                                               ? Math.max(0, Math.min(1,
                                                                   attemptRow.entry.result.points / attemptRow.entry.result.maxPoints))
                                                               : 0)
                                        height: parent.height
                                        radius: 4
                                        color: Design.accentBlue(Theme.dark)
                                    }
                                }
                                Text {
                                    text: attemptRow.entry.result.points + " / " + attemptRow.entry.result.maxPoints
                                    color: Theme.ink
                                    font.pixelSize: 12
                                    font.weight: Font.DemiBold
                                }
                                Text {
                                    Layout.preferredWidth: 120
                                    text: qsTr("%1 of %2 correct").arg(attemptRow.entry.result.correct).arg(attemptRow.entry.result.total)
                                    color: Design.muted(Theme.dark)
                                    font.pixelSize: 11
                                    horizontalAlignment: Text.AlignRight
                                }
                                Chip {
                                    text: qsTr("Review")
                                    tint: Design.accentViolet(Theme.dark)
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
}
