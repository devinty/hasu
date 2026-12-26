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
    property string screenName: "exam"

    readonly property var current: exam.current
    readonly property bool typedQuestion: current.labels !== undefined && current.labels.length === 0
    readonly property int selectedConfidence: {
        if (current.confidence === "Guessing") return 0
        if (current.confidence === "Unsure") return 1
        if (current.confidence === "Certain") return 2
        return -1
    }
    readonly property var confidenceNames: ["Guessing", "Unsure", "Certain"]

    function syncTyped() {
        var text = exam.current.typed !== undefined ? exam.current.typed : ""
        if (!typedField.activeFocus)
            typedField.text = text
        if (!descriptiveField.activeFocus)
            descriptiveField.text = text
    }

    function leave() {
        if (exam.busy)
            return
        exam.reset()
        nav.showRoot("dashboard")
    }

    Connections {
        target: exam
        function onChanged() { root.syncTyped() }
        function onStarted() { root.syncTyped() }
    }

    ModalDialog {
        id: confirmSubmit
        anchors.centerIn: parent
        modal: true
        title: qsTr("Submit with unanswered questions?")
        standardButtons: Dialog.Yes | Dialog.No
        onAccepted: exam.submit()

        Text {
            width: 380
            text: qsTr("%1 of %2 questions are unanswered. Blank answers score as blank; you cannot return to this attempt after submitting.")
                  .arg(exam.total - exam.answeredCount).arg(exam.total)
            color: Theme.ink
            wrapMode: Text.WordWrap
        }
        background: Rectangle {
            color: Theme.surface
            radius: 24
            border.width: 1
            border.color: Design.hairline(Theme.dark)
        }
    }

    ModalDialog {
        id: confirmLeave
        anchors.centerIn: parent
        modal: true
        title: qsTr("Leave this examination?")
        standardButtons: Dialog.Yes | Dialog.No
        onAccepted: root.leave()

        Text {
            width: 380
            text: qsTr("Your responses in this attempt will be discarded. Nothing is submitted to Kernel, so no result is recorded.")
            color: Theme.ink
            wrapMode: Text.WordWrap
        }
        background: Rectangle {
            color: Theme.surface
            radius: 24
            border.width: 1
            border.color: Design.hairline(Theme.dark)
        }
    }

    ColumnLayout {
        anchors.fill: parent
        anchors.leftMargin: 36
        anchors.rightMargin: 36
        anchors.topMargin: 24
        anchors.bottomMargin: 24
        spacing: 12

        // Header
        RowLayout {
            Layout.fillWidth: true
            spacing: 14

            ColumnLayout {
                spacing: 2
                Text {
                    text: exam.reviewSession ? qsTr("SPACED REVIEW IN PROGRESS")
                                              : qsTr("EXAMINATION IN PROGRESS")
                    color: Design.muted(Theme.dark)
                    font.pixelSize: 10
                    font.weight: Font.DemiBold
                    font.letterSpacing: 1.6
                }
                RowLayout {
                    spacing: 10
                    Text {
                        text: qsTr("Question %1 of %2").arg(exam.index + 1).arg(exam.total)
                        color: Theme.ink
                        font.pixelSize: 20
                        font.weight: Font.Bold
                        textFormat: Text.PlainText
                    }
                    Chip {
                        visible: current.section !== undefined && current.section.length > 0
                        text: current.section !== undefined ? current.section : ""
                        tint: Design.accentViolet(Theme.dark)
                    }
                    Chip {
                        visible: current.topic !== undefined && current.topic.length > 0
                        text: current.topic !== undefined ? current.topic : ""
                        tint: Design.muted(Theme.dark)
                    }
                }
            }

            Item { Layout.fillWidth: true }

            ColumnLayout {
                spacing: 0
                Text {
                    Layout.alignment: Qt.AlignRight
                    text: Design.elapsed(exam.elapsedMs)
                    color: Theme.ink
                    font.pixelSize: 22
                    font.weight: Font.Bold
                    font.family: "monospace"
                    textFormat: Text.PlainText
                }
                Text {
                    Layout.alignment: Qt.AlignRight
                    text: qsTr("elapsed (not a limit)")
                    color: Design.faint(Theme.dark)
                    font.pixelSize: 10
                }
            }

            Action {
                emphasized: false
                text: qsTr("Leave")
                enabled: !exam.busy
                onClicked: confirmLeave.open()
            }
        }

        // Answered progress
        Rectangle {
            Layout.fillWidth: true
            height: 6
            radius: 3
            color: Design.hairline(Theme.dark)
            Rectangle {
                width: parent.width * (exam.total > 0 ? exam.answeredCount / exam.total : 0)
                height: parent.height
                radius: 3
                color: Design.accentBlue(Theme.dark)
                Behavior on width {
                    enabled: !Theme.reducedMotion
                    NumberAnimation { duration: 220; easing.type: Easing.OutCubic }
                }
            }
        }

        RowLayout {
            Layout.fillWidth: true
            Layout.fillHeight: true
            spacing: 18

            // Question card
            Surface {
                objectName: "examQuestionSurface"
                Layout.fillWidth: true
                Layout.minimumWidth: 0
                Layout.preferredWidth: 0
                Layout.fillHeight: true

                ColumnLayout {
                    anchors.fill: parent
                    spacing: 12

                    Item {
                        Layout.fillWidth: true
                        Layout.fillHeight: true

                        Flickable {
                            id: questionFlick
                            objectName: "questionFlick"
                            anchors.fill: parent
                            clip: true
                            contentWidth: width
                            contentHeight: questionColumn.implicitHeight
                            boundsBehavior: Flickable.StopAtBounds
                            ScrollBar.vertical: ScrollBar {}

                            ColumnLayout {
                                id: questionColumn
                                width: questionFlick.width
                                spacing: 14

                                Text {
                                    Layout.fillWidth: true
                                    visible: current.scenario !== undefined && current.scenario.length > 0
                                    text: current.scenario !== undefined ? current.scenario : ""
                                    color: Design.muted(Theme.dark)
                                    font.pixelSize: 13
                                    font.italic: true
                                    wrapMode: Text.WordWrap
                                    textFormat: Text.PlainText
                                }

                                Text {
                                    objectName: "examQuestionPrompt"
                                    Layout.fillWidth: true
                                    text: current.prompt !== undefined ? current.prompt : ""
                                    color: Theme.ink
                                    font.pixelSize: 27
                                    font.weight: Font.DemiBold
                                    wrapMode: Text.WordWrap
                                    lineHeight: 1.1
                                    textFormat: Text.PlainText
                                }

                                RowLayout {
                                    spacing: 8
                                    Chip {
                                        visible: current.multiple === true
                                        text: qsTr("Choose all that apply")
                                        tint: Design.warning(Theme.dark)
                                    }
                                    Chip {
                                        visible: current.type !== undefined && current.type.length > 0
                                        text: current.type !== undefined ? current.type : ""
                                        tint: Design.muted(Theme.dark)
                                    }
                                    Item { Layout.fillWidth: true }
                                }

                                // Choice questions
                                ColumnLayout {
                                    Layout.fillWidth: true
                                    spacing: 8
                                    visible: !root.typedQuestion

                                    Repeater {
                                        model: current.labels !== undefined ? current.labels : []
                                        delegate: OptionCard {
                                            required property int index
                                            required property string modelData
                                            objectName: "option-" + index
                                            Layout.fillWidth: true
                                            optionIndex: index
                                            text: modelData
                                            multiple: root.current.multiple === true
                                            selected: root.current.selected !== undefined
                                                      && root.current.selected.indexOf(index) >= 0
                                            onToggled: exam.toggleChoice(index)
                                        }
                                    }
                                }

                                // Typed questions
                                ColumnLayout {
                                    Layout.fillWidth: true
                                    spacing: 8
                                    visible: root.typedQuestion

                                    Text {
                                        text: qsTr("YOUR RESPONSE")
                                        color: Design.muted(Theme.dark)
                                        font.pixelSize: 10
                                        font.weight: Font.DemiBold
                                        font.letterSpacing: 1.4
                                    }
                                    Field {
                                        id: typedField
                                        objectName: "typedAnswerShort"
                                        Layout.fillWidth: true
                                        visible: current.type !== "descriptive"
                                        placeholderText: current.type === "numerical"
                                                         ? qsTr("Type a number")
                                                         : qsTr("Type your answer")
                                        onTextEdited: exam.setTyped(text)
                                        Accessible.name: qsTr("Typed answer")
                                    }
                                    TextAreaField {
                                        id: descriptiveField
                                        objectName: "typedAnswer"
                                        Layout.fillWidth: true
                                        visible: current.type === "descriptive"
                                        label: qsTr("Descriptive answer")
                                        placeholderText: qsTr("Write your response")
                                        onTextChanged: {
                                            if (activeFocus)
                                                exam.setTyped(text)
                                        }
                                    }
                                    Text {
                                        Layout.fillWidth: true
                                        visible: current.type === "descriptive"
                                        text: qsTr("Descriptive responses remain pending until graded outside Kernel ABI 1; Kernel records them but Desktop cannot grade them.")
                                        color: Design.faint(Theme.dark)
                                        font.pixelSize: 11
                                        wrapMode: Text.WordWrap
                                    }
                                }

                                // Confidence
                                ColumnLayout {
                                    Layout.fillWidth: true
                                    spacing: 6
                                    Text {
                                        text: qsTr("HOW CERTAIN ARE YOU?")
                                        color: Design.muted(Theme.dark)
                                        font.pixelSize: 10
                                        font.weight: Font.DemiBold
                                        font.letterSpacing: 1.4
                                    }
                                    RowLayout {
                                        spacing: 6
                                        Repeater {
                                            model: root.confidenceNames
                                            delegate: Chip {
                                                required property int index
                                                required property string modelData
                                                interactive: true
                                                text: modelData
                                                tint: root.selectedConfidence === index ? Design.accentViolet(Theme.dark)
                                                                                         : Design.muted(Theme.dark)
                                                fill: root.selectedConfidence === index ? Design.accentVioletSoft(Theme.dark)
                                                                                          : "transparent"
                                                onTapped: exam.setConfidence(root.selectedConfidence === index ? "" : modelData)
                                            }
                                        }
                                        Item { Layout.fillWidth: true }
                                        Text {
                                            text: qsTr("Optional · never affects scoring")
                                            color: Design.faint(Theme.dark)
                                            font.pixelSize: 11
                                        }
                                    }
                                }

                                Item { Layout.preferredHeight: 8 }
                            }
                        }
                    }
                }
            }

            // Navigator
            Surface {
                objectName: "examNavigatorSurface"
                Layout.preferredWidth: 252
                Layout.minimumWidth: 0
                Layout.fillHeight: true

                ColumnLayout {
                    anchors.fill: parent
                    spacing: 10

                    Text {
                        text: qsTr("NAVIGATOR")
                        color: Design.muted(Theme.dark)
                        font.pixelSize: 10
                        font.weight: Font.DemiBold
                        font.letterSpacing: 1.4
                    }
                    Text {
                        text: qsTr("%1 answered of %2").arg(exam.answeredCount).arg(exam.total)
                        color: Theme.ink
                        font.pixelSize: 15
                        font.weight: Font.DemiBold
                    }

                    GridView {
                        id: questionNavigator
                        objectName: "examNavigator"
                        Layout.fillWidth: true
                        Layout.fillHeight: true
                        clip: true
                        cellWidth: 42
                        cellHeight: 42
                        model: exam.total
                        activeFocusOnTab: true
                        keyNavigationEnabled: true
                        Accessible.role: Accessible.List
                        Accessible.name: qsTr("Question navigator")
                        Accessible.description: exam.total > 0
                                                ? qsTr("Question %1 of %2")
                                                      .arg(exam.index + 1).arg(exam.total)
                                                : qsTr("No questions")
                        onCurrentIndexChanged: {
                            if (activeFocus && currentIndex !== exam.index)
                                exam.goTo(currentIndex)
                        }
                        Keys.onReturnPressed: exam.goTo(currentIndex)
                        Keys.onSpacePressed: exam.goTo(currentIndex)
                        Connections {
                            target: exam
                            function onChanged() {
                                if (questionNavigator.currentIndex !== exam.index)
                                    questionNavigator.currentIndex = exam.index
                            }
                        }

                        delegate: Item {
                            required property int index
                            width: 42
                            height: 42
                            Accessible.role: Accessible.Button
                            Accessible.name: qsTr("Question %1, %2")
                                             .arg(index + 1)
                                             .arg(exam.answeredAt(index) ? qsTr("answered")
                                                                        : qsTr("not answered"))
                            Accessible.onPressAction: {
                                questionNavigator.forceActiveFocus()
                                if (questionNavigator.currentIndex === index)
                                    exam.goTo(index)
                                else
                                    questionNavigator.currentIndex = index
                            }
                            Rectangle {
                                anchors.centerIn: parent
                                width: 34
                                height: 34
                                radius: 11
                                color: index === exam.index ? Design.accentBlue(Theme.dark)
                                                            : exam.answeredAt(index) ? Design.accentBlueSoft(Theme.dark)
                                                                                     : Design.glass(Theme.dark)
                                border.width: 1
                                border.color: index === exam.index ? Design.accentBlue(Theme.dark)
                                                                   : Design.hairline(Theme.dark)
                                Rectangle {
                                    anchors.fill: parent
                                    anchors.margins: -3
                                    radius: 14
                                    color: "transparent"
                                    border.width: questionNavigator.activeFocus
                                                  && index === questionNavigator.currentIndex ? 2 : 0
                                    border.color: Design.accentViolet(Theme.dark)
                                }
                                Text {
                                    anchors.centerIn: parent
                                    text: index + 1
                                    color: index === exam.index ? (Theme.dark ? "#101828" : "#ffffff") : Theme.ink
                                    font.pixelSize: 11
                                    font.weight: Font.DemiBold
                                }
                            }
                            TapHandler {
                                onTapped: {
                                    questionNavigator.forceActiveFocus()
                                    if (questionNavigator.currentIndex === index)
                                        exam.goTo(index)
                                    else
                                        questionNavigator.currentIndex = index
                                }
                            }
                        }
                    }

                    Rectangle {
                        Layout.fillWidth: true
                        height: 1
                        color: Design.hairline(Theme.dark)
                    }

                    Text {
                        Layout.fillWidth: true
                        text: exam.settingsSummary
                        color: Design.faint(Theme.dark)
                        font.pixelSize: 11
                        wrapMode: Text.WordWrap
                        textFormat: Text.PlainText
                    }

                    Action {
                        Layout.fillWidth: true
                        emphasized: false
                        text: qsTr("Previous")
                        enabled: exam.index > 0
                        onClicked: exam.previous()
                    }
                    Action {
                        objectName: "nextQuestion"
                        Layout.fillWidth: true
                        text: exam.index < exam.total - 1 ? qsTr("Next question") : qsTr("Review answers")
                        onClicked: {
                            if (exam.index < exam.total - 1)
                                exam.next()
                            else if (exam.answeredCount < exam.total)
                                confirmSubmit.open()
                            else
                                exam.submit()
                        }
                    }
                    Action {
                        objectName: "submitExamination"
                        Layout.fillWidth: true
                        emphasized: false
                        text: exam.busy ? qsTr("Scoring…") : qsTr("Submit attempt")
                        enabled: !exam.busy && exam.total > 0
                        onClicked: {
                            if (exam.answeredCount < exam.total)
                                confirmSubmit.open()
                            else
                                exam.submit()
                        }
                    }
                }
            }
        }

        // Footer status
        RowLayout {
            Layout.fillWidth: true
            spacing: 12
            Text {
                Layout.fillWidth: true
                text: exam.busy ? qsTr("Kernel is selecting or scoring this attempt…")
                                : qsTr("Answers remain on this machine. Kernel owns scoring and persistence.")
                color: exam.busy ? Design.accentBlue(Theme.dark) : Design.faint(Theme.dark)
                font.pixelSize: 11
            }
            Text {
                text: qsTr("%1% answered").arg(exam.total > 0 ? Math.round(100 * exam.answeredCount / exam.total) : 0)
                color: Design.muted(Theme.dark)
                font.pixelSize: 11
            }
        }
    }

    BusyIndicator {
        anchors.centerIn: parent
        running: exam.busy
        visible: exam.busy
        width: 64
        height: 64
    }

    Component.onCompleted: syncTyped()
}
