import QtQuick
import QtQuick.Controls
import QtQuick.Window
import QtQuick.Layouts
import Hasu.Motion 1.0
import "../Design.js" as Design
import "../components"

Item {
    id: root
    objectName: historical ? "historicalResultsScreenRoot" : "resultsScreenRoot"
    property var nav: null
    property string screenName: "results"
    property var review: null
    property var reviewDetails: null
    property var ratedRows: ({})
    property var reviewJobId: 0
    property string reviewRow: ""
    property string reviewRating: ""
    property string reviewNotice: ""
    property bool reviewLoading: false
    property string reviewError: ""

    readonly property bool historical: review !== null && review !== undefined
    readonly property bool reviewSession: !historical && exam.reviewSession
    readonly property var result: historical
                                             ? (reviewDetails !== null ? reviewDetails.result
                                                                        : (review.result !== undefined ? review.result : ({})))
                                             : exam.result
    readonly property var items: buildItems()
    readonly property int total: result.total !== undefined ? result.total : 0
    readonly property int correct: result.correct !== undefined ? result.correct : 0
    readonly property int wrong: result.wrong !== undefined ? result.wrong : 0
    readonly property int blank: result.blank !== undefined ? result.blank : 0
    readonly property int pending: result.pending !== undefined ? result.pending : 0
    readonly property real points: result.points !== undefined ? result.points : 0
    readonly property real maxPoints: result.maxPoints !== undefined ? result.maxPoints : 0
    readonly property real fraction: maxPoints > 0 ? Math.max(0, Math.min(1, points / maxPoints)) : 0
    readonly property var sections: result.sections !== undefined ? result.sections : []

    Connections {
        target: history
        function onReviewLoaded(jobId, ok, details, error) {
            if (jobId !== root.reviewJobId)
                return
            root.reviewJobId = 0
            root.reviewLoading = false
            if (!ok) {
                root.reviewError = error
                return
            }
            root.reviewError = ""
            root.reviewDetails = details
        }
        function onReviewCompleted(jobId, result) {
            if (jobId !== root.reviewJobId)
                return
            root.reviewJobId = 0
            if (result.cancelled) {
                root.reviewNotice = ""
                return
            }
            if (result.ok && root.reviewRow.length > 0) {
                var updatedRatings = Object.assign({}, root.ratedRows)
                updatedRatings[root.reviewRow] = root.reviewRating
                root.ratedRows = updatedRatings
            }
            root.reviewNotice = result.ok
                    ? qsTr("Next review %1").arg(result.dueText)
                    : result.error
            nav.notify(root.reviewNotice)
        }
    }

    Component.onCompleted: {
        if (root.historical)
            root.loadHistoricalReview()
    }

    function loadHistoricalReview() {
        if (!historical || reviewLoading || reviewDetails !== null)
            return
        reviewLoading = true
        reviewError = ""
        var sessionId = review.sessionId !== undefined ? review.sessionId : String(review.session)
        reviewJobId = history.loadReview(sessionId)
        if (reviewJobId === 0) {
            reviewLoading = false
            reviewError = history.error
        }
    }

    function buildItems() {
        var rows = []
        if (!historical) {
            var source = exam.reviewItems
            var reviewRows = exam.reviewRows
            for (var i = 0; i < source.length; i++) {
                var item = source[i]
                rows.push({
                    title: item.prompt !== undefined ? item.prompt : qsTr("Question %1").arg(i + 1),
                    body: item.scenario !== undefined ? item.scenario : "",
                    choices: item.choices !== undefined ? item.choices : [],
                    selected: item.selected !== undefined ? item.selected : [],
                    answer: item.answer !== undefined ? item.answer : "",
                    answerKey: "",
                    state: item.state !== undefined ? item.state : "",
                    confidence: item.confidence !== undefined ? item.confidence : "",
                    row: reviewSession && i < reviewRows.length ? reviewRows[i] : ""
                })
            }
            return rows
        }
        if (reviewDetails === null)
            return rows
        var ids = reviewDetails.rows !== undefined ? reviewDetails.rows : []
        var questions = reviewDetails.questions !== undefined ? reviewDetails.questions : []
        var displayItems = reviewDetails.displayItems !== undefined ? reviewDetails.displayItems : []
        var answerKeys = reviewDetails.answerKeys !== undefined ? reviewDetails.answerKeys : []
        var responses = reviewDetails.responses !== undefined ? reviewDetails.responses : []
        var states = reviewDetails.result !== undefined && reviewDetails.result.states !== undefined
                ? reviewDetails.result.states : []
        for (var j = 0; j < ids.length; j++) {
            var question = questions[j] !== undefined ? questions[j] : ({})
            var info = displayItems[j] !== undefined ? displayItems[j] : ({})
            var response = responses[j] !== undefined ? responses[j] : ({})
            var selection = response.selection !== undefined ? response.selection : []
            var labels = info.choices !== undefined ? info.choices : []
            var answer = ""
            if (labels.length > 0 && selection.length > 0) {
                var chosen = []
                for (var k = 0; k < selection.length; k++) {
                    var choice = selection[k]
                    chosen.push(choice >= 0 && choice < labels.length ? labels[choice] : String(choice))
                }
                answer = chosen.join(", ")
            } else if (selection.length > 0) {
                answer = selection.join(", ")
            } else if (response.typed !== undefined) {
                answer = String(response.typed)
            }
            rows.push({
                title: info.title !== undefined ? info.title
                       : question.prompt !== undefined ? question.prompt
                       : qsTr("Question row %1").arg(ids[j]),
                body: info.body !== undefined ? info.body
                      : question.scenario !== undefined ? question.scenario : "",
                choices: labels,
                selected: selection,
                answer: answer,
                answerKey: answerKeys[j] !== undefined ? answerKeys[j] : "",
                state: states[j] !== undefined ? states[j] : "",
                confidence: response.confidence !== undefined ? response.confidence : "",
                row: String(ids[j])
            })
        }
        return rows
    }

    function whenLabel() {
        if (historical)
            return review.when !== undefined ? review.when : qsTr("Completed attempt")
        return qsTr("Just completed")
    }

    function leave() {
        if (!historical)
            exam.reset()
        nav.showRoot("dashboard")
    }

    function rate(row, rating) {
        if (history.busy || root.reviewJobId !== 0)
            return
        reviewRow = String(row)
        reviewRating = rating
        reviewNotice = qsTr("Saving review schedule…")
        reviewJobId = history.rate(row, rating)
        if (reviewJobId === 0) {
            reviewNotice = history.error
            nav.notify(reviewNotice)
        }
    }

    ScrollView {
        objectName: "resultsScrollView"
        anchors.fill: parent
        anchors.bottomMargin: 104
        contentWidth: availableWidth
        clip: true
        ScrollBar.horizontal.policy: ScrollBar.AlwaysOff

        ColumnLayout {
            width: Math.min(1160, parent.width - 64)
            x: (parent.width - width) / 2
            spacing: 18
            // Keep the final review cards clear of the floating navigation island.
            Layout.bottomMargin: 120

            RowLayout {
                Layout.topMargin: 32
                Layout.fillWidth: true
                spacing: 14

                Action {
                    emphasized: false
                    text: qsTr("Back")
                    onClicked: {
                        if (root.historical)
                            nav.back()
                        else
                            root.leave()
                    }
                }

                ColumnLayout {
                    spacing: 2
                    Text {
                        text: qsTr("RESULT")
                        color: Design.muted(Theme.dark)
                        font.pixelSize: 11
                        font.weight: Font.DemiBold
                        font.letterSpacing: 1.6
                    }
                    Text {
                        text: qsTr("Examination result")
                        color: Theme.ink
                        font.pixelSize: 30
                        font.weight: Font.Bold
                    }
                }

                Item { Layout.fillWidth: true }

                Chip {
                    text: root.whenLabel()
                    tint: Design.muted(Theme.dark)
                }
                Chip {
                    text: root.historical ? qsTr("Historical review")
                          : root.reviewSession ? qsTr("Spaced review") : qsTr("Immediate review")
                    tint: root.historical ? Design.accentViolet(Theme.dark)
                          : root.reviewSession ? Design.accentViolet(Theme.dark)
                                               : Design.accentBlue(Theme.dark)
                }
            }

            RowLayout {
                Layout.fillWidth: true
                spacing: 18

                Surface {
                    Layout.preferredWidth: 330
                    Layout.preferredHeight: 260

                    ColumnLayout {
                        anchors.fill: parent
                        spacing: 4
                        Text {
                            text: qsTr("SCORE")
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
                                width: 168
                                height: 168
                                value: root.fraction
                                tint: root.fraction >= 0.7 ? Design.positive(Theme.dark)
                                                           : root.fraction >= 0.4 ? Design.warning(Theme.dark)
                                                                                  : Design.negative(Theme.dark)
                                title: Design.percent(root.fraction)
                                caption: qsTr("%1 / %2 points").arg(root.points).arg(root.maxPoints)
                            }
                        }
                    }
                }

                ColumnLayout {
                    Layout.fillWidth: true
                    Layout.preferredHeight: 260
                    spacing: 12

                    RowLayout {
                        Layout.fillWidth: true
                        spacing: 10
                        StatCard {
                            label: qsTr("Correct")
                            value: String(root.correct)
                            caption: qsTr("%1 graded").arg(root.result.gradable !== undefined ? root.result.gradable : root.correct + root.wrong)
                            tint: Design.positive(Theme.dark)
                        }
                        StatCard {
                            label: qsTr("Wrong")
                            value: String(root.wrong)
                            caption: root.result.penalty !== undefined && root.result.penalty > 0
                                     ? qsTr("Penalty %1").arg(root.result.penalty)
                                     : qsTr("No penalty")
                            tint: Design.negative(Theme.dark)
                        }
                        StatCard {
                            label: qsTr("Blank")
                            value: String(root.blank)
                            caption: qsTr("Unanswered")
                            tint: Design.muted(Theme.dark)
                        }
                        StatCard {
                            label: qsTr("Pending")
                            value: String(root.pending)
                            caption: qsTr("Manual grading")
                            tint: Design.warning(Theme.dark)
                        }
                    }

                    Surface {
                        Layout.fillWidth: true
                        Layout.fillHeight: true

                        ColumnLayout {
                            anchors.fill: parent
                            spacing: 8
                            Text {
                                text: qsTr("SECTION BREAKDOWN")
                                color: Design.muted(Theme.dark)
                                font.pixelSize: 10
                                font.weight: Font.DemiBold
                                font.letterSpacing: 1.4
                            }
                            Text {
                                Layout.fillWidth: true
                                visible: root.sections.length === 0
                                text: qsTr("Kernel returned no scored section breakdown for this attempt.")
                                color: Design.muted(Theme.dark)
                                font.pixelSize: 13
                                wrapMode: Text.WordWrap
                            }
                            Repeater {
                                model: root.sections
                                delegate: RowLayout {
                                    required property var modelData
                                    Layout.fillWidth: true
                                    spacing: 10
                                    Text {
                                        Layout.preferredWidth: 200
                                        text: modelData.name !== undefined && modelData.name.length > 0
                                              ? modelData.name : qsTr("Unassigned")
                                        color: Theme.ink
                                        font.pixelSize: 13
                                        elide: Text.ElideRight
                                    }
                                    Rectangle {
                                        Layout.fillWidth: true
                                        height: 8
                                        radius: 4
                                        color: Design.hairline(Theme.dark)
                                        Rectangle {
                                            width: parent.width * (modelData.total > 0
                                                                   ? Math.max(0, Math.min(1, modelData.correct / modelData.total))
                                                                   : 0)
                                            height: parent.height
                                            radius: 4
                                            color: Design.accentBlue(Theme.dark)
                                        }
                                    }
                                    Text {
                                        text: modelData.correct + " / " + modelData.total
                                        color: Design.muted(Theme.dark)
                                        font.pixelSize: 12
                                    }
                                }
                            }
                        }
                    }
                }
            }

            Surface {
                Layout.fillWidth: true
                implicitHeight: 108
                RowLayout {
                    anchors.fill: parent
                    spacing: 14
                    Text {
                        text: "◇"
                        color: Design.accentBlue(Theme.dark)
                        font.pixelSize: 32
                    }
                    ColumnLayout {
                        Layout.fillWidth: true
                        spacing: 2
                        Text {
                            text: qsTr("What Kernel reveals")
                            color: Theme.ink
                            font.pixelSize: 14
                            font.weight: Font.DemiBold
                        }
                        Text {
                            Layout.fillWidth: true
                            text: root.historical
                                  ? qsTr("This review uses the question, response and grading snapshot saved with this attempt. Desktop does not recalculate scores or invent explanations.")
                                  : root.reviewSession
                                  ? qsTr("Spaced-review scoring is separate from scheduling. Record Again, Hard, Good or Easy below to update Kernel’s schedule.")
                                  : qsTr("Kernel grading is authoritative. Pending descriptive answers remain ungraded until the supported review workflow resolves them.")
                            color: Design.muted(Theme.dark)
                            font.pixelSize: 12
                            wrapMode: Text.WordWrap
                        }
                    }
                    ColumnLayout {
                        spacing: 2
                        Text {
                            Layout.alignment: Qt.AlignRight
                            text: root.historical
                                  ? qsTr("%1 questions").arg(root.total)
                                  : Design.elapsed(exam.elapsedMs)
                            color: Theme.ink
                            font.pixelSize: 18
                            font.weight: Font.Bold
                        }
                        Text {
                            Layout.alignment: Qt.AlignRight
                            text: root.historical ? qsTr("recorded attempt") : qsTr("this attempt, no limit")
                            color: Design.faint(Theme.dark)
                            font.pixelSize: 10
                        }
                    }
                }
            }

            Text {
                text: qsTr("QUESTION REVIEW")
                color: Design.muted(Theme.dark)
                font.pixelSize: 11
                font.weight: Font.DemiBold
                font.letterSpacing: 1.5
                Layout.topMargin: 4
            }

            Repeater {
                model: root.items
                delegate: Surface {
                    id: reviewCard
                    required property int index
                    required property var modelData
                    Layout.fillWidth: true
                    implicitHeight: contentColumn.implicitHeight + 36

                    ColumnLayout {
                        id: contentColumn
                        anchors.left: parent.left
                        anchors.right: parent.right
                        anchors.top: parent.top
                        spacing: 8

                        RowLayout {
                            Layout.fillWidth: true
                            spacing: 10
                            Rectangle {
                                width: 28
                                height: 28
                                radius: 9
                                color: Design.hairline(Theme.dark)
                                Text {
                                    anchors.centerIn: parent
                                    text: index + 1
                                    color: Theme.ink
                                    font.pixelSize: 11
                                    font.weight: Font.Bold
                                }
                            }
                            Text {
                                Layout.fillWidth: true
                                text: modelData.title
                                color: Theme.ink
                                font.pixelSize: 16
                                font.weight: Font.DemiBold
                                wrapMode: Text.WordWrap
                                textFormat: Text.PlainText
                            }
                            Chip {
                                text: Design.stateLabel(modelData.state)
                                tint: Design.stateColour(modelData.state, Theme.dark)
                                visible: modelData.state !== ""
                            }
                        }

                        Text {
                            Layout.fillWidth: true
                            visible: modelData.body.length > 0
                            text: modelData.body
                            color: Design.muted(Theme.dark)
                            font.pixelSize: 13
                            font.italic: true
                            wrapMode: Text.WordWrap
                            textFormat: Text.PlainText
                        }

                        ColumnLayout {
                            Layout.fillWidth: true
                            spacing: 4
                            visible: modelData.choices.length > 0
                            Repeater {
                                model: modelData.choices
                                delegate: Rectangle {
                                    required property int index
                                    required property string modelData
                                    Layout.fillWidth: true
                                    implicitHeight: 36
                                    radius: 10
                                    color: reviewCard.modelData.selected.indexOf(index) >= 0 ? Design.selected(Theme.dark)
                                                                                  : Design.glass(Theme.dark)
                                    border.width: 1
                                    border.color: reviewCard.modelData.selected.indexOf(index) >= 0 ? Design.accentBlue(Theme.dark)
                                                                                          : Design.hairline(Theme.dark)
                                    RowLayout {
                                        anchors.fill: parent
                                        anchors.leftMargin: 10
                                        anchors.rightMargin: 10
                                        spacing: 8
                                        Text {
                                            text: reviewCard.modelData.selected.indexOf(index) >= 0 ? "●" : "○"
                                            color: reviewCard.modelData.selected.indexOf(index) >= 0 ? Design.accentBlue(Theme.dark)
                                                                                          : Design.faint(Theme.dark)
                                            font.pixelSize: 11
                                        }
                                        Text {
                                            Layout.fillWidth: true
                                            text: modelData
                                            color: Theme.ink
                                            font.pixelSize: 13
                                            elide: Text.ElideRight
                                            textFormat: Text.PlainText
                                        }
                                    }
                                }
                            }
                        }

                        Text {
                            Layout.fillWidth: true
                            visible: modelData.answerKey.length > 0
                            text: qsTr("Stored answer key: %1").arg(modelData.answerKey)
                            color: Design.muted(Theme.dark)
                            font.pixelSize: 12
                            wrapMode: Text.WordWrap
                            textFormat: Text.PlainText
                        }

                        RowLayout {
                            Layout.fillWidth: true
                            spacing: 10
                            Text {
                                text: qsTr("Your answer")
                                color: Design.faint(Theme.dark)
                                font.pixelSize: 11
                            }
                            Text {
                                Layout.fillWidth: true
                                text: modelData.answer.length > 0 ? modelData.answer : qsTr("Not answered")
                                color: Theme.ink
                                font.pixelSize: 13
                                wrapMode: Text.WordWrap
                                textFormat: Text.PlainText
                            }
                            Chip {
                                visible: modelData.confidence.length > 0
                                text: modelData.confidence
                                tint: Design.accentViolet(Theme.dark)
                            }
                        }

                        RowLayout {
                            Layout.fillWidth: true
                            spacing: 6
                            visible: (root.historical || root.reviewSession) && modelData.row.length > 0
                            Text {
                                text: root.reviewSession ? qsTr("Rate this review") : qsTr("Schedule review")
                                color: Design.faint(Theme.dark)
                                font.pixelSize: 11
                            }
                            Repeater {
                                model: ["Again", "Hard", "Good", "Easy"]
                                delegate: Chip {
                                    required property string modelData
                                    objectName: "reviewRating-" + modelData
                                    interactive: !history.busy && root.reviewJobId === 0
                                                 && root.ratedRows[reviewCard.modelData.row] === undefined
                                    text: modelData
                                    tint: root.ratedRows[reviewCard.modelData.row] === modelData
                                          ? Design.accentViolet(Theme.dark) : Design.muted(Theme.dark)
                                    fill: root.ratedRows[reviewCard.modelData.row] === modelData
                                          ? Design.accentVioletSoft(Theme.dark) : "transparent"
                                    onTapped: root.rate(reviewCard.modelData.row, modelData)
                                }
                            }
                        }

                        Text {
                            Layout.fillWidth: true
                            visible: root.historical && root.reviewJobId !== 0
                                     && root.reviewRow === reviewCard.modelData.row
                            text: root.reviewNotice
                            color: Design.muted(Theme.dark)
                            font.pixelSize: 12
                        }
                                    Text {
                                        Layout.fillWidth: true
                                        visible: root.ratedRows[reviewCard.modelData.row] !== undefined
                                                 && ((root.historical || root.reviewSession)
                                                     && reviewCard.modelData.row.length > 0)
                                        text: qsTr("Recorded rating: %1. Kernel updated this row’s schedule.")
                                              .arg(root.ratedRows[reviewCard.modelData.row])
                                        color: Design.muted(Theme.dark)
                                        font.pixelSize: 12
                                        wrapMode: Text.WordWrap
                                    }
                    }
                }
            }

            Text {
                objectName: "historicalReviewStatus"
                Layout.fillWidth: true
                visible: root.historical && (root.reviewLoading || root.reviewError.length > 0)
                text: root.reviewError.length > 0 ? root.reviewError
                      : qsTr("Loading the saved question and response snapshot…")
                color: root.reviewError.length > 0 ? Design.negative(Theme.dark)
                                                   : Design.muted(Theme.dark)
                font.pixelSize: 13
                wrapMode: Text.WordWrap
            }

            RowLayout {
                Layout.fillWidth: true
                Layout.topMargin: 8
                spacing: 12
                Action {
                    objectName: "resultsDone"
                    text: qsTr("Done")
                    onClicked: root.leave()
                }
                Action {
                    emphasized: false
                    text: qsTr("Practise again")
                    onClicked: {
                        if (!root.historical)
                            exam.reset()
                        nav.push("examSetup")
                    }
                }
                Item { Layout.fillWidth: true }
                Text {
                    text: qsTr("Review reflects exactly what Kernel recorded.")
                    color: Design.faint(Theme.dark)
                    font.pixelSize: 11
                }
            }

            Item { Layout.preferredHeight: 110 }
        }
    }
}
