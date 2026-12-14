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
                                value: analytics.graded > 0 ? analytics.accuracy : 0
                                tint: Design.accentBlue(Theme.dark)
                                title: analytics.graded > 0 ? Design.percent(analytics.accuracy) : "—"
                                caption: analytics.graded > 0
                                         ? qsTr("%1 graded · %2 rows seen").arg(analytics.graded).arg(analytics.attemptedRows)
                                         : qsTr("Complete an attempt")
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
                                value: analytics.retentionGraded > 0 ? analytics.retentionRate : 0
                                tint: Design.accentViolet(Theme.dark)
                                title: analytics.retentionGraded > 0 ? Design.percent(analytics.retentionRate) : "—"
                                caption: analytics.retentionGraded > 0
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
                        visible: history.count === 0
                        text: qsTr("Attempts appear here after Kernel records a completed examination.")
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
                            Layout.fillWidth: true
                            height: 52
                            radius: 12
                            color: hover.hovered ? Design.hover(Theme.dark) : "transparent"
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
                                onTapped: nav.push("results", { review: attemptRow.entry })
                            }
                        }
                    }
                }
            }

            Text {
                Layout.fillWidth: true
                visible: analytics.error.length > 0
                text: analytics.error
                color: Design.negative(Theme.dark)
                font.pixelSize: 13
                wrapMode: Text.WordWrap
            }

            Item { Layout.preferredHeight: 110 }
        }
    }
}
