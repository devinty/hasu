import QtQuick
import QtQuick.Controls
import QtQuick.Layouts
import Hasu.Motion 1.0
import "../Design.js" as Design
import "../components"

Item {
    id: root
    objectName: "studyCollectionsPane"
    property var nav: null
    property string activeId: ""
    property int detailTab: 0
    property var memberIds: []
    property var savedMemberIds: []
    property var memberDetails: ({})
    property var selectedCandidateRows: []
    property string candidateSearch: ""
    property string localError: ""
    property var openJobId: 0
    property var saveJobId: 0
    property var deleteJobId: 0
    property bool savingNewCollection: false
    property string pendingPracticeId: ""
    readonly property bool dirty: memberIds.join(",") !== savedMemberIds.join(",")
    property string previousSearch: ""
    property string previousSection: ""
    property string previousTopic: ""
    property string previousExam: ""
    property string previousType: ""
    property bool previousDeleted: false

    function selectCollection(id) {
        if (dirty || collections.busy)
            return
        activeId = id
        detailTab = 0
        memberIds = []
        savedMemberIds = []
        memberDetails = ({})
        localError = ""
        openJobId = collections.open(id)
    }

    function toggleCandidate(rowId, selected) {
        var next = selectedCandidateRows.slice()
        var index = next.indexOf(rowId)
        if (selected && index < 0 && memberIds.indexOf(rowId) < 0)
            next.push(rowId)
        else if (!selected && index >= 0)
            next.splice(index, 1)
        selectedCandidateRows = next
    }

    function candidateDetails(rowId) {
        for (var index = 0; index < bankFilter.count; index++) {
            var question = bankFilter.at(index)
            if (question["rowId"] === rowId)
                return {
                    rowId: rowId,
                    title: question["title"],
                    section: question["section"],
                    topic: question["topic"],
                    deleted: false,
                    available: true
                }
        }
        return { rowId: rowId, title: qsTr("Question row %1").arg(rowId),
                 section: "", topic: "", deleted: false, available: false }
    }

    function addSelectedRows() {
        var next = memberIds.slice()
        var details = Object.assign({}, memberDetails)
        for (var index = 0; index < selectedCandidateRows.length; index++) {
            var rowId = selectedCandidateRows[index]
            if (next.indexOf(rowId) < 0) {
                next.push(rowId)
                details[rowId] = candidateDetails(rowId)
            }
        }
        memberIds = next
        memberDetails = details
        selectedCandidateRows = []
    }

    function moveMember(index, offset) {
        var target = index + offset
        if (target < 0 || target >= memberIds.length)
            return
        var next = memberIds.slice()
        var value = next[index]
        next[index] = next[target]
        next[target] = value
        memberIds = next
    }

    function createCollection() {
        var id = collectionIdField.text.trim()
        if (id.length === 0) {
            localError = qsTr("Enter a name for the question collection.")
            return
        }
        if (collections.indexOfId(id) >= 0) {
            localError = qsTr("That name is already in use. Select the saved collection to update it.")
            return
        }
        localError = ""
        savingNewCollection = true
        saveJobId = collections.save(id, [])
        if (saveJobId > 0)
            collectionIdField.text = ""
        else {
            savingNewCollection = false
            localError = collections.error
        }
    }

    function saveMembers() {
        if (activeId.length === 0)
            return
        savingNewCollection = false
        saveJobId = collections.save(activeId, memberIds)
        if (saveJobId === 0)
            localError = collections.error
    }

    function startPractice() {
        if (activeId.length === 0 || memberIds.length === 0)
            return
        pendingPracticeId = activeId
        openJobId = collections.open(activeId)
        if (openJobId === 0) {
            pendingPracticeId = ""
            localError = collections.error
        }
    }

    Timer {
        id: candidateSearchTimer
        interval: 260
        repeat: false
        onTriggered: bankFilter.search = questionSearch.text
    }

    Component.onCompleted: {
        previousSearch = bankFilter.search
        previousSection = bankFilter.section
        previousTopic = bankFilter.topic
        previousExam = bankFilter.exam
        previousType = bankFilter.type
        previousDeleted = bank.deletedOnly
        bankFilter.clearFilters()
        bank.setDeletedOnly(false)
        bank.load()
    }
    Component.onDestruction: {
        candidateSearchTimer.stop()
        bankFilter.clearFilters()
        bankFilter.search = previousSearch
        bankFilter.section = previousSection
        bankFilter.topic = previousTopic
        bankFilter.exam = previousExam
        bankFilter.type = previousType
        bank.setDeletedOnly(previousDeleted)
    }

    Connections {
        target: collections
        function onOperationFinished(jobId, operation, id, ok, result, rows, error) {
            if (operation === "open" && id === root.activeId) {
                root.openJobId = 0
                if (!ok) {
                    root.localError = error
                    if (root.pendingPracticeId === id)
                        root.pendingPracticeId = ""
                    return
                }
                var memberIds = []
                var details = ({})
                for (var index = 0; index < rows.length; index++) {
                    var rowId = rows[index]["rowId"]
                    memberIds.push(rowId)
                    details[rowId] = rows[index]
                }
                root.memberIds = memberIds
                root.savedMemberIds = memberIds.slice()
                root.memberDetails = details
                if (root.pendingPracticeId === id) {
                    exam.startPractice(memberIds)
                }
            } else if (operation === "save" && jobId === root.saveJobId) {
                root.saveJobId = 0
                if (!ok) {
                    root.savingNewCollection = false
                    root.localError = error
                    return
                }
                root.activeId = id
                if (root.savingNewCollection) {
                    root.memberIds = []
                    root.savedMemberIds = []
                    root.memberDetails = ({})
                    root.detailTab = 0
                } else {
                    root.memberIds = root.memberIds.slice()
                    root.savedMemberIds = root.memberIds.slice()
                }
                root.savingNewCollection = false
                root.localError = ""
                nav.notify(qsTr("Question collection saved."))
            } else if (operation === "remove" && jobId === root.deleteJobId) {
                root.deleteJobId = 0
                if (!ok) {
                    root.localError = error
                    return
                }
                root.activeId = ""
                root.memberIds = []
                root.savedMemberIds = []
                root.memberDetails = ({})
                root.localError = ""
                nav.notify(qsTr("Question collection deleted. Its questions were not changed."))
            } else if (!ok && operation !== "reload") {
                root.localError = error
            }
        }
    }

    Connections {
        target: exam
        function onStarted() {
            if (root.pendingPracticeId.length > 0)
                root.pendingPracticeId = ""
        }
        function onFailed(error) {
            if (root.pendingPracticeId.length === 0)
                return
            root.pendingPracticeId = ""
            root.localError = qsTr("Kernel could not start this exact-row practice. Review the saved members; deleted or ineligible questions are not removed automatically. %1").arg(error)
        }
    }

    ColumnLayout {
        anchors.fill: parent
        anchors.margins: 12
        spacing: 12

        RowLayout {
            Layout.fillWidth: true
            spacing: 8
            Field {
                id: collectionIdField
                objectName: "newQuestionCollectionName"
                Layout.fillWidth: true
                placeholderText: qsTr("New collection name")
                maximumLength: 160
                Accessible.name: qsTr("New question collection name")
            }
            Action {
                objectName: "createQuestionCollection"
                text: qsTr("Create collection")
                enabled: workspace.open && !workspace.busy && !collections.busy && !root.dirty
                onClicked: root.createCollection()
            }
        }

        Text {
            Layout.fillWidth: true
            text: qsTr("Collections keep exact question rows in a deliberate order. Saving changes only this collection; removing a member never deletes its question. Kernel validates eligibility when practice starts.")
            color: Design.muted(Theme.dark)
            font.pixelSize: 13
            wrapMode: Text.WordWrap
        }

        RowLayout {
            Layout.fillWidth: true
            Layout.fillHeight: true
            spacing: 12

            Surface {
                objectName: "questionCollectionListSurface"
                Layout.fillWidth: true
                Layout.fillHeight: true
                Layout.minimumWidth: 0
                Layout.preferredWidth: 0
                ColumnLayout {
                    anchors.fill: parent
                    spacing: 8
                    Text {
                        text: qsTr("SAVED COLLECTIONS")
                        color: Design.muted(Theme.dark)
                        font.pixelSize: 11
                        font.weight: Font.DemiBold
                        font.letterSpacing: 1.3
                    }
                    ListView {
                        id: collectionList
                        objectName: "questionCollectionList"
                        Layout.fillWidth: true
                        Layout.fillHeight: true
                        clip: true
                        spacing: 6
                        model: collections
                        delegate: Action {
                            required property string id
                            required property int count
                            objectName: "questionCollection-" + id
                            Layout.fillWidth: true
                            emphasized: id === root.activeId
                            enabled: !collections.busy && !root.dirty
                            text: qsTr("%1 · %2 question(s)").arg(id).arg(count)
                            onClicked: root.selectCollection(id)
                        }
                        ScrollBar.vertical: ScrollBar {}
                    }
                    Text {
                        objectName: "questionCollectionsEmpty"
                        Layout.fillWidth: true
                        visible: collections.loaded && collections.count === 0 && !collections.busy
                        text: qsTr("No question collections yet. Create one above, then add selected bank questions.")
                        color: Design.muted(Theme.dark)
                        font.pixelSize: 13
                        wrapMode: Text.WordWrap
                    }
                }
            }

            Surface {
                objectName: "questionCollectionDetailSurface"
                Layout.fillWidth: true
                Layout.fillHeight: true
                Layout.minimumWidth: 0
                Layout.preferredWidth: 0
                ScrollView {
                    id: collectionDetailScroll
                    objectName: "questionCollectionDetailScroll"
                    anchors.fill: parent
                    clip: true
                    contentWidth: availableWidth
                    ScrollBar.vertical: ScrollBar { policy: ScrollBar.AlwaysOn }
                    ColumnLayout {
                        width: collectionDetailScroll.availableWidth
                        spacing: 8
                        RowLayout {
                        Layout.fillWidth: true
                        Text {
                            Layout.fillWidth: true
                            text: root.activeId.length > 0 ? root.activeId : qsTr("Select a collection")
                            color: Theme.ink
                            font.pixelSize: 18
                            font.weight: Font.DemiBold
                            elide: Text.ElideRight
                        }
                        Action {
                            objectName: "deleteQuestionCollection"
                            text: qsTr("Delete")
                            emphasized: false
                            visible: root.activeId.length > 0
                            enabled: !collections.busy
                                     && !root.dirty
                            onClicked: deleteCollectionDialog.open()
                        }
                    }
                    Text {
                        Layout.fillWidth: true
                        text: root.activeId.length > 0
                              ? qsTr("%1 ordered member(s)").arg(root.memberIds.length)
                              : qsTr("Choose a saved collection to review its members or create an empty one.")
                        color: Design.muted(Theme.dark)
                        font.pixelSize: 12
                        wrapMode: Text.WordWrap
                    }
                    RowLayout {
                        objectName: "questionCollectionDetailTabs"
                        Layout.fillWidth: true
                        visible: root.activeId.length > 0
                        Action {
                            objectName: "questionCollectionMembersTab"
                            Layout.fillWidth: true
                            text: qsTr("Members · %1").arg(root.memberIds.length)
                            emphasized: root.detailTab === 0
                            onClicked: root.detailTab = 0
                        }
                        Action {
                            objectName: "questionCollectionAddTab"
                            Layout.fillWidth: true
                            text: qsTr("Add questions")
                            emphasized: root.detailTab === 1
                            enabled: !collections.busy && !root.dirty
                            onClicked: root.detailTab = 1
                        }
                    }
                    RowLayout {
                        Layout.fillWidth: true
                        visible: root.activeId.length > 0
                        Action {
                            objectName: "addSelectedCollectionQuestions"
                            text: qsTr("Add selected")
                            emphasized: false
                            visible: root.detailTab === 1
                            enabled: root.activeId.length > 0 && root.selectedCandidateRows.length > 0
                            onClicked: root.addSelectedRows()
                        }
                        Item { Layout.fillWidth: true }
                        Action {
                            objectName: "saveQuestionCollection"
                            text: qsTr("Save order")
                            visible: root.detailTab === 0 && root.dirty
                            enabled: root.activeId.length > 0 && root.dirty && !collections.busy
                            onClicked: root.saveMembers()
                        }
                        StateBadge {
                            objectName: "questionCollectionSavedBadge"
                            visible: root.activeId.length > 0 && root.detailTab === 0 && !root.dirty
                            text: qsTr("Saved")
                            tone: "positive"
                            compact: true
                        }
                        Action {
                            objectName: "practiceQuestionCollection"
                            text: qsTr("Practice")
                            visible: root.detailTab === 0
                            enabled: root.activeId.length > 0 && root.memberIds.length > 0
                                     && !root.dirty && !collections.busy && !exam.busy && !exam.active
                            onClicked: root.startPractice()
                        }
                    }
                    ListView {
                        id: memberList
                        objectName: "questionCollectionMembers"
                        Layout.fillWidth: true
                        Layout.minimumHeight: root.memberIds.length > 0
                                              ? Math.min(110, root.memberIds.length * 54) : 0
                        Layout.preferredHeight: root.memberIds.length > 0
                                                ? Math.min(145, Math.max(82, root.height * 0.18))
                                                : 0
                        visible: root.detailTab === 0 && root.activeId.length > 0
                                 && root.memberIds.length > 0
                        clip: true
                        spacing: 4
                        model: root.memberIds
                        delegate: Rectangle {
                            required property int index
                            required property var modelData
                            readonly property var details: root.memberDetails[modelData]
                                                           || root.candidateDetails(modelData)
                            objectName: "questionCollectionMember-" + index
                            width: memberList.width
                            height: Math.max(44, Math.min(52, memberRow.implicitHeight + 2))
                            radius: 11
                            color: Design.glass(Theme.dark)
                            RowLayout {
                                id: memberRow
                                anchors.fill: parent
                                anchors.leftMargin: 10
                                anchors.rightMargin: 6
                                Text {
                                    Layout.fillWidth: true
                                    text: parent.parent.details["available"]
                                          ? parent.parent.details["title"]
                                          : qsTr("Unavailable question · row %1").arg(modelData)
                                    color: Theme.ink
                                    font.pixelSize: 12
                                    wrapMode: Text.WordWrap
                                    maximumLineCount: 2
                                    elide: Text.ElideRight
                                }
                                StateBadge {
                                    visible: parent.parent.details["deleted"]
                                             || !parent.parent.details["available"]
                                    text: parent.parent.details["deleted"] ? qsTr("In trash")
                                           : qsTr("Unavailable")
                                    tone: parent.parent.details["deleted"] ? "warning" : "danger"
                                    compact: true
                                }
                                Action {
                                    objectName: "questionCollectionMoveUp-" + index
                                    text: qsTr("↑")
                                    Layout.preferredWidth: 34
                                    Layout.preferredHeight: 34
                                    implicitWidth: 34
                                    implicitHeight: 34
                                    emphasized: false
                                    enabled: index > 0
                                    onClicked: root.moveMember(index, -1)
                                    Accessible.name: qsTr("Move question row up")
                                }
                                Action {
                                    objectName: "questionCollectionMoveDown-" + index
                                    text: qsTr("↓")
                                    Layout.preferredWidth: 34
                                    Layout.preferredHeight: 34
                                    implicitWidth: 34
                                    implicitHeight: 34
                                    emphasized: false
                                    enabled: index < root.memberIds.length - 1
                                    onClicked: root.moveMember(index, 1)
                                    Accessible.name: qsTr("Move question row down")
                                }
                                Action {
                                    objectName: "questionCollectionRemove-" + index
                                    text: qsTr("Remove")
                                    Layout.preferredHeight: 34
                                    implicitHeight: 34
                                    emphasized: false
                                    onClicked: {
                                        var next = root.memberIds.slice()
                                        next.splice(index, 1)
                                        root.memberIds = next
                                    }
                                    Accessible.name: qsTr("Remove question from collection")
                                }
                            }
                        }
                        ScrollBar.vertical: ScrollBar {}
                    }
                    Text {
                        Layout.fillWidth: true
                        visible: root.detailTab === 0 && root.activeId.length > 0
                                 && root.memberIds.length === 0
                        text: qsTr("This collection is empty. Search the bank below and add questions.")
                        color: Design.muted(Theme.dark)
                        font.pixelSize: 12
                        wrapMode: Text.WordWrap
                    }
                    Rectangle {
                        Layout.fillWidth: true
                        height: 1
                        visible: root.detailTab === 1 && root.activeId.length > 0
                        color: Design.hairline(Theme.dark)
                    }
                    RowLayout {
                        Layout.fillWidth: true
                        visible: root.detailTab === 1 && root.activeId.length > 0
                        Field {
                            id: questionSearch
                            objectName: "collectionQuestionSearch"
                            Layout.fillWidth: true
                            placeholderText: qsTr("Find bank questions by prompt")
                            maximumLength: 1024
                            onTextChanged: candidateSearchTimer.restart()
                            Accessible.name: qsTr("Search questions to add")
                        }
                        Action {
                            objectName: "collectionCandidatePrevious"
                            text: qsTr("Previous")
                            emphasized: false
                            enabled: bank.canPreviousPage && !bank.busy
                            onClicked: bank.previousPage()
                        }
                        Action {
                            objectName: "collectionCandidateNext"
                            text: qsTr("Next")
                            emphasized: false
                            enabled: bank.canNextPage && !bank.busy
                            onClicked: bank.nextPage()
                        }
                    }
                    ListView {
                        id: candidateList
                        objectName: "collectionQuestionCandidates"
                        Layout.fillWidth: true
                        Layout.minimumHeight: root.detailTab === 1 && root.activeId.length > 0 ? 96 : 0
                        Layout.preferredHeight: root.detailTab === 1 && root.activeId.length > 0
                                                ? Math.min(150, Math.max(96, root.height * 0.18))
                                                : 0
                        visible: root.detailTab === 1 && root.activeId.length > 0
                        clip: true
                        spacing: 3
                        model: bankFilter
                        delegate: CheckBox {
                            id: control
                            required property string rowId
                            required property string title
                            objectName: "collectionCandidate-" + rowId
                            width: candidateList.width
                            text: title
                            checked: root.selectedCandidateRows.indexOf(rowId) >= 0
                                     || root.memberIds.indexOf(rowId) >= 0
                            enabled: root.memberIds.indexOf(rowId) < 0
                            Accessible.name: root.memberIds.indexOf(rowId) >= 0
                                             ? qsTr("Already in this collection: %1").arg(title)
                                             : qsTr("Add question: %1").arg(title)
                            onToggled: root.toggleCandidate(rowId, checked)
                            indicator: Rectangle {
                                x: control.leftPadding
                                y: parent.height / 2 - height / 2
                                implicitWidth: 18
                                implicitHeight: 18
                                radius: 5
                                color: control.checked ? Design.accentViolet(Theme.dark)
                                                      : Design.glassStrong(Theme.dark)
                                border.width: control.visualFocus ? 2 : 1
                                border.color: control.visualFocus ? Design.accentBlue(Theme.dark)
                                                                  : Design.hairline(Theme.dark)
                                Text {
                                    anchors.centerIn: parent
                                    text: control.checked ? "✓" : ""
                                    color: Theme.onAccent
                                    font.pixelSize: 12
                                    font.bold: true
                                }
                            }
                            contentItem: Text {
                                leftPadding: control.indicator.width + control.spacing
                                text: root.memberIds.indexOf(control.rowId) >= 0
                                      ? qsTr("%1 · Already added").arg(control.text)
                                      : control.text
                                font: control.font
                                color: Theme.ink
                                verticalAlignment: Text.AlignVCenter
                                elide: Text.ElideRight
                                textFormat: Text.PlainText
                            }
                        }
                        ScrollBar.vertical: ScrollBar {}
                    }
                    Text {
                        Layout.fillWidth: true
                        visible: root.detailTab === 1 && root.activeId.length > 0
                        text: bank.busy ? qsTr("Loading matching questions…")
                              : qsTr("Page %1 · %2 questions shown").arg(bank.pageNumber).arg(bank.count)
                        color: Design.muted(Theme.dark)
                        font.pixelSize: 11
                    }
                    }
                }
            }
        }

        Text {
            objectName: "questionCollectionError"
            Layout.fillWidth: true
            visible: root.localError.length > 0 || collections.error.length > 0
            text: root.localError.length > 0 ? root.localError : collections.error
            color: Design.negative(Theme.dark)
            font.pixelSize: 12
            wrapMode: Text.WordWrap
            textFormat: Text.PlainText
        }
    }

    ModalDialog {
        id: deleteCollectionDialog
        objectName: "deleteQuestionCollectionDialog"
        modal: true
        title: qsTr("Delete question collection?")
        standardButtons: Dialog.NoButton
        width: Math.min(440, root.width - 40)
        ColumnLayout {
            width: parent.width
            spacing: 12
            Text {
                Layout.fillWidth: true
                text: qsTr("Only the saved ordered row list will be deleted. Questions, examination history and other collections are unchanged.")
                color: Theme.ink
                font.pixelSize: 14
                wrapMode: Text.WordWrap
            }
            RowLayout {
                Layout.fillWidth: true
                Item { Layout.fillWidth: true }
                Action {
                    objectName: "cancelDeleteQuestionCollection"
                    text: qsTr("Cancel")
                    emphasized: false
                    onClicked: deleteCollectionDialog.close()
                }
                Action {
                    objectName: "confirmDeleteQuestionCollection"
                    text: qsTr("Delete collection")
                    onClicked: {
                        root.deleteJobId = collections.remove(root.activeId)
                        if (root.deleteJobId === 0)
                            root.localError = collections.error
                        deleteCollectionDialog.close()
                    }
                }
            }
        }
    }
}