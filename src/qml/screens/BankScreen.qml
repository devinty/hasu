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
    property bool showTrash: false
    readonly property var detail: {
        var rowCount = bankFilter.count
        var selectedIndex = list.currentIndex
        return selectedIndex >= 0 && selectedIndex < rowCount
                ? bankFilter.at(selectedIndex) : ({})
    }
    property string editingRowId: ""
    property int editingRevision: 0
    property string editorType: ""
    property string editError: ""
    property var pendingMutationJob: 0
    property string pendingMutationAction: ""
    readonly property var selectedRevision: revisionList.currentIndex >= 0
                                                    && revisionList.currentIndex < bank.revisionHistory.length
                                               ? bank.revisionHistory[revisionList.currentIndex] : null

    function openEditor(rowId, revision, sourceJson, advanced) {
        var fields = bank.editorFields(rowId)
        editingRowId = rowId
        editingRevision = revision
        editorType = fields["type"] || ""
        editError = ""
        promptEditor.text = fields["prompt"] || ""
        scenarioEditor.text = fields["scenario"] || ""
        examEditor.text = fields["exam"] || ""
        sectionEditor.text = fields["section"] || ""
        topicEditor.text = fields["topic"] || ""
        choicesJsonEditor.text = fields["choicesJson"] || ""
        answerJsonEditor.text = fields["answerJson"] || ""
        questionJsonEditor.text = sourceJson
        advancedQuestionEditor.checked = advanced === true
        editQuestionDialog.open()
    }

    function saveQuestion() {
        var fields = {
            prompt: promptEditor.text,
            scenario: scenarioEditor.text,
            exam: examEditor.text,
            section: sectionEditor.text,
            topic: topicEditor.text,
            choicesJson: choicesJsonEditor.text,
            answerJson: answerJsonEditor.text
        }
        var jobId = advancedQuestionEditor.checked
                ? bank.reviseQuestion(editingRowId, editingRevision, questionJsonEditor.text)
                : bank.reviseQuestionFields(editingRowId, editingRevision, fields)
        if (jobId === 0) {
            editError = bank.error
            return
        }
        pendingMutationJob = jobId
        pendingMutationAction = "edited"
    }

    function useCurrentVersion() {
        var fields = bank.editorFields(detail.rowId)
        if (!fields["rowId"])
            return
        editingRowId = fields["rowId"]
        editingRevision = fields["revision"]
        editorType = fields["type"] || ""
        promptEditor.text = fields["prompt"] || ""
        scenarioEditor.text = fields["scenario"] || ""
        examEditor.text = fields["exam"] || ""
        sectionEditor.text = fields["section"] || ""
        topicEditor.text = fields["topic"] || ""
        choicesJsonEditor.text = fields["choicesJson"] || ""
        answerJsonEditor.text = fields["answerJson"] || ""
        questionJsonEditor.text = fields["sourceJson"] || ""
        advancedQuestionEditor.checked = false
        editError = ""
    }

    function syncFilterFields() {
        if (searchField.text !== bankFilter.search)
            searchField.text = bankFilter.search
        if (sectionFilter.text !== bankFilter.section)
            sectionFilter.text = bankFilter.section
        if (topicFilter.text !== bankFilter.topic)
            topicFilter.text = bankFilter.topic
        if (examFilter.text !== bankFilter.exam)
            examFilter.text = bankFilter.exam
        if (typeFilter.text !== bankFilter.type)
            typeFilter.text = bankFilter.type
    }

    function changeVisibility(deleted) {
        var jobId = bank.setDeleted(detail.rowId, detail.revision, deleted)
        if (jobId === 0) {
            nav.notify(bank.error)
            return
        }
        pendingMutationJob = jobId
        pendingMutationAction = deleted ? "removed" : "restored"
        visibilityDialog.close()
    }

    Timer {
        id: searchDebounce
        interval: 280
        repeat: false
        onTriggered: bankFilter.search = searchField.text
    }

    Timer {
        id: facetDebounce
        interval: 260
        repeat: false
        onTriggered: bankFilter.setFacets(sectionFilter.text.trim(), topicFilter.text.trim(),
                                         examFilter.text.trim(), typeFilter.text.trim())
    }

    Component.onCompleted: {
        root.showTrash = bank.deletedOnly
        root.syncFilterFields()
    }

    Connections {
        target: bank
        function onMutationFinished(jobId, ok, error) {
            if (jobId !== root.pendingMutationJob)
                return
            root.pendingMutationJob = 0
            if (!ok) {
                root.editError = error
                nav.notify(error)
                return
            }
            if (root.pendingMutationAction === "edited")
                editQuestionDialog.close()
            nav.notify(root.pendingMutationAction === "edited" ? qsTr("Question revision saved.")
                       : root.pendingMutationAction === "removed" ? qsTr("Question moved to trash.")
                       : qsTr("Question restored."))
            root.pendingMutationAction = ""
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
                        text: root.showTrash ? qsTr("Trash") : qsTr("%1 active").arg(workspace.questionCount)
                        tint: Design.accentBlue(Theme.dark)
                    }
                }
            }

            Item { Layout.fillWidth: true }

            Field {
                id: searchField
                objectName: "bankSearch"
                Layout.preferredWidth: 340
                placeholderText: qsTr("Search question prompts")
                maximumLength: 1024
                onTextChanged: searchDebounce.restart()
                Accessible.name: qsTr("Search question bank")
            }

            Action {
                objectName: "bankTrashToggle"
                emphasized: false
                text: root.showTrash ? qsTr("Active") : qsTr("Trash")
                enabled: workspace.open && !workspace.busy
                onClicked: {
                    root.showTrash = !root.showTrash
                    bank.setDeletedOnly(root.showTrash)
                }
            }

            Action {
                objectName: "bankImportButton"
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
            objectName: "bankExactFilters"
            Layout.fillWidth: true
            spacing: 8
            Field {
                id: sectionFilter
                objectName: "bankSectionFilter"
                Layout.fillWidth: true
                Layout.preferredWidth: 160
                Layout.minimumWidth: 90
                maximumLength: 512
                placeholderText: qsTr("Section")
                Accessible.name: qsTr("Exact section filter")
                onTextChanged: facetDebounce.restart()
            }
            Field {
                id: topicFilter
                objectName: "bankTopicFilter"
                Layout.fillWidth: true
                Layout.preferredWidth: 160
                Layout.minimumWidth: 90
                maximumLength: 512
                placeholderText: qsTr("Topic")
                Accessible.name: qsTr("Exact topic filter")
                onTextChanged: facetDebounce.restart()
            }
            Field {
                id: examFilter
                objectName: "bankExamFilter"
                Layout.fillWidth: true
                Layout.preferredWidth: 160
                Layout.minimumWidth: 90
                maximumLength: 512
                placeholderText: qsTr("Exam")
                Accessible.name: qsTr("Exact exam filter")
                onTextChanged: facetDebounce.restart()
            }
            Field {
                id: typeFilter
                objectName: "bankTypeFilter"
                Layout.fillWidth: true
                Layout.preferredWidth: 150
                Layout.minimumWidth: 90
                maximumLength: 128
                placeholderText: qsTr("Type")
                Accessible.name: qsTr("Exact question type filter")
                ToolTip.visible: hovered
                ToolTip.text: qsTr("Use the Kernel question type, such as choice, numerical or descriptive.")
                onTextChanged: facetDebounce.restart()
            }
            Action {
                objectName: "clearQuestionBankFilters"
                text: qsTr("Clear")
                emphasized: false
                enabled: searchField.text.length > 0 || sectionFilter.text.length > 0
                         || topicFilter.text.length > 0 || examFilter.text.length > 0
                         || typeFilter.text.length > 0 || bankFilter.section.length > 0
                         || bankFilter.topic.length > 0 || bankFilter.exam.length > 0
                         || bankFilter.type.length > 0
                Accessible.name: qsTr("Clear all question bank filters")
                onClicked: {
                    searchField.text = ""
                    sectionFilter.text = ""
                    topicFilter.text = ""
                    examFilter.text = ""
                    typeFilter.text = ""
                    searchDebounce.stop()
                    facetDebounce.stop()
                    bankFilter.clearFilters()
                }
            }
        }

        RowLayout {
            Layout.fillWidth: true
            Layout.fillHeight: true
            spacing: 16

            Surface {
                objectName: "bankListSurface"
                Layout.minimumWidth: 0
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
                        onCurrentIndexChanged: root.showRaw = false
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
                            implicitHeight: Math.max(
                                80,
                                rowItemColumnLayout.implicitHeight
                                + rowItemColumnLayout.anchors.topMargin
                                + rowItemColumnLayout.anchors.bottomMargin
                            )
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
                                id: rowItemColumnLayout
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

                        ColumnLayout {
                            objectName: "bankEmptyPanel"
                            anchors.centerIn: parent
                            width: parent.width - 40
                            spacing: 12
                            visible: bankFilter.count === 0

                            Text {
                                objectName: "bankEmptyState"
                                Layout.fillWidth: true
                                text: workspace.busy ? qsTr("Opening workspace…")
                                      : !workspace.open ? qsTr("Choose a workspace to view its questions.")
                                      : bank.busy ? qsTr("Loading questions…")
                                      : bank.error.length > 0 ? bank.error
                                      : !bank.loaded ? qsTr("Waiting for question data…")
                                      : root.showTrash && bank.count === 0 ? qsTr("Trash is empty. Removed questions can be restored here.")
                                      : workspace.questionCount === 0 ? qsTr("No questions yet. Import a file to begin.")
                                      : qsTr("No questions match your current filters.")
                                color: bank.error.length > 0 && !bank.busy
                                       ? Design.negative(Theme.dark) : Design.muted(Theme.dark)
                                font.pixelSize: 14
                                wrapMode: Text.WordWrap
                                horizontalAlignment: Text.AlignHCenter
                                textFormat: Text.PlainText
                            }

                            Action {
                                objectName: "bankEmptyAction"
                                Layout.alignment: Qt.AlignHCenter
                                visible: workspace.open && !workspace.busy && !bank.busy
                                         && (bank.error.length > 0 || bank.loaded)
                                emphasized: bank.count === 0 && bank.error.length === 0
                                text: bank.error.length > 0 ? qsTr("Try again")
                                      : workspace.questionCount === 0 && !root.showTrash ? qsTr("Import questions")
                                      : qsTr("Clear filters")
                                onClicked: {
                                    if (bank.error.length > 0)
                                        bank.load()
                                    else if (workspace.questionCount === 0 && !root.showTrash)
                                        nav.push("transfer")
                                    else {
                                        bankFilter.clearFilters()
                                        searchField.text = ""
                                        searchDebounce.stop()
                                    }
                                }
                            }
                        }
                    }

                    RowLayout {
                        objectName: "bankPagination"
                        Layout.fillWidth: true
                        spacing: 8
                        Action {
                            objectName: "bankPreviousPage"
                            text: qsTr("Previous")
                            emphasized: false
                            enabled: bank.canPreviousPage && !bank.busy
                            onClicked: bank.previousPage()
                        }
                        Text {
                            objectName: "bankPageStatus"
                            Layout.fillWidth: true
                            text: qsTr("Page %1 · %2 shown").arg(bank.pageNumber).arg(bank.count)
                            color: Design.muted(Theme.dark)
                            font.pixelSize: 12
                            horizontalAlignment: Text.AlignHCenter
                            Accessible.name: text
                        }
                        Action {
                            objectName: "bankNextPage"
                            text: qsTr("Next")
                            emphasized: false
                            enabled: bank.canNextPage && !bank.busy
                            onClicked: bank.nextPage()
                        }
                    }
                }
            }

            Surface {
                objectName: "bankDetail"
                Layout.fillWidth: true
                Layout.minimumWidth: 0
                Layout.preferredWidth: 0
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

                        RowLayout {
                            objectName: "questionBankActions"
                            Layout.fillWidth: true
                            visible: detail.title !== undefined && !root.showRaw
                            spacing: 8
                            Text {
                                text: qsTr("Revision %1").arg(detail.revision)
                                color: Design.muted(Theme.dark)
                                font.pixelSize: 12
                                Layout.fillWidth: true
                            }
                            Action {
                                objectName: "editQuestion"
                                text: qsTr("Edit source")
                                emphasized: true
                                enabled: !bank.busy && !detail.deleted
                                onClicked: root.openEditor(detail.rowId, detail.revision, detail.sourceJson)
                            }
                            Action {
                                objectName: "questionRevisions"
                                text: qsTr("Revisions")
                                emphasized: false
                                enabled: !bank.busy
                                onClicked: {
                                    bank.loadRevisions(detail.rowId)
                                    revisionDialog.open()
                                }
                            }
                            Action {
                                objectName: "questionVisibility"
                                text: detail.deleted ? qsTr("Restore") : qsTr("Move to trash")
                                emphasized: false
                                enabled: !bank.busy
                                onClicked: {
                                    if (detail.deleted)
                                        root.changeVisibility(false)
                                    else
                                        visibilityDialog.open()
                                }
                            }
                        }

                        Text {
                            Layout.fillWidth: true
                            visible: detail.deleted === true && !root.showRaw
                            text: qsTr("This question is in the workspace trash. Restore it to include it in active browsing and future selections.")
                            color: Design.muted(Theme.dark)
                            font.pixelSize: 13
                            wrapMode: Text.WordWrap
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
        function onChanged() { root.syncFilterFields() }
    }

    Connections {
        target: bank
        function onChanged() { root.showTrash = bank.deletedOnly }
    }

    ModalDialog {
        id: editQuestionDialog
        objectName: "editQuestionDialog"
        modal: true
        title: qsTr("Edit question source")
        width: Math.min(720, root.width - 40)
        standardButtons: Dialog.NoButton
        onClosed: root.editError = ""

        ColumnLayout {
            width: parent.width
            spacing: 10
            ScrollView {
                id: questionEditorScroll
                objectName: "questionEditorScroll"
                Layout.fillWidth: true
                Layout.preferredHeight: Math.min(470, root.height * 0.59)
                clip: true
                ColumnLayout {
                    width: questionEditorScroll.availableWidth
                    spacing: 10
                    Text {
                        Layout.fillWidth: true
                        text: qsTr("Type: %1 · Row %2 · Revision %3")
                              .arg(root.editorType || qsTr("unspecified"))
                              .arg(root.editingRowId).arg(root.editingRevision)
                        color: Design.muted(Theme.dark)
                        font.pixelSize: 12
                    }
                    Text {
                        Layout.fillWidth: true
                        text: qsTr("Edit common fields below. The source identifier, choice representation and unedited metadata stay intact. Kernel validates every saved revision.")
                        color: Design.muted(Theme.dark)
                        font.pixelSize: 13
                        wrapMode: Text.WordWrap
                    }
                    Field {
                        id: promptEditor
                        objectName: "questionPromptEditor"
                        Layout.fillWidth: true
                        placeholderText: qsTr("Question prompt")
                        Accessible.name: qsTr("Question prompt")
                    }
                    TextArea {
                        id: scenarioEditor
                        objectName: "questionScenarioEditor"
                        Layout.fillWidth: true
                        Layout.preferredHeight: 76
                        placeholderText: qsTr("Scenario or inherited context")
                        wrapMode: TextEdit.Wrap
                        color: Theme.ink
                        placeholderTextColor: Design.faint(Theme.dark)
                        Accessible.name: qsTr("Scenario or context")
                        background: Rectangle {
                            radius: 14
                            color: Design.glass(Theme.dark)
                            border.width: scenarioEditor.activeFocus ? 2 : 1
                            border.color: scenarioEditor.activeFocus ? Design.accentBlue(Theme.dark)
                                                                       : Design.hairline(Theme.dark)
                        }
                    }
                    RowLayout {
                        Layout.fillWidth: true
                        spacing: 8
                        Field {
                            id: sectionEditor
                            objectName: "questionSectionEditor"
                            Layout.fillWidth: true
                            placeholderText: qsTr("Section")
                            Accessible.name: qsTr("Section")
                        }
                        Field {
                            id: topicEditor
                            objectName: "questionTopicEditor"
                            Layout.fillWidth: true
                            placeholderText: qsTr("Topic")
                            Accessible.name: qsTr("Topic")
                        }
                        Field {
                            id: examEditor
                            objectName: "questionExamEditor"
                            Layout.fillWidth: true
                            placeholderText: qsTr("Exam")
                            Accessible.name: qsTr("Exam")
                        }
                    }
                    Text {
                        Layout.fillWidth: true
                        visible: choicesJsonEditor.visible
                        text: qsTr("Choices as JSON. Arrays or keyed objects are supported; retain the existing shape unless intentionally changing it.")
                        color: Design.muted(Theme.dark)
                        font.pixelSize: 12
                        wrapMode: Text.WordWrap
                    }
                    TextArea {
                        id: choicesJsonEditor
                        objectName: "questionChoicesEditor"
                        Layout.fillWidth: true
                        Layout.preferredHeight: 90
                        visible: ["choice", "multiplechoice", "truefalse"].indexOf(
                                         root.editorType.toLowerCase().replace(/[^a-z]/g, "")) >= 0
                        placeholderText: qsTr("[\"First option\", \"Second option\"]")
                        wrapMode: TextEdit.WrapAnywhere
                        font.family: "monospace"
                        font.pixelSize: 12
                        color: Theme.ink
                        placeholderTextColor: Design.faint(Theme.dark)
                        Accessible.name: qsTr("Choices as JSON")
                        background: Rectangle {
                            radius: 14
                            color: Design.glass(Theme.dark)
                            border.width: choicesJsonEditor.activeFocus ? 2 : 1
                            border.color: choicesJsonEditor.activeFocus ? Design.accentBlue(Theme.dark)
                                                                         : Design.hairline(Theme.dark)
                        }
                    }
                    Text {
                        Layout.fillWidth: true
                        text: ["choice", "multiplechoice", "truefalse"].indexOf(
                                  root.editorType.toLowerCase().replace(/[^a-z]/g, "")) >= 0
                              ? qsTr("Correct-answer JSON. Typical choice keys use zero-based option indices, for example [0, 2].")
                              : qsTr("Accepted-answer JSON. Keep the existing type and representation unless intentionally changing the key.")
                        color: Design.muted(Theme.dark)
                        font.pixelSize: 12
                        wrapMode: Text.WordWrap
                    }
                    TextArea {
                        id: answerJsonEditor
                        objectName: "questionAnswerEditor"
                        Layout.fillWidth: true
                        Layout.preferredHeight: 76
                        placeholderText: qsTr("Answer key as JSON, e.g. [\"42\"] or [0]")
                        wrapMode: TextEdit.WrapAnywhere
                        font.family: "monospace"
                        font.pixelSize: 12
                        color: Theme.ink
                        placeholderTextColor: Design.faint(Theme.dark)
                        Accessible.name: qsTr("Answer key as JSON")
                        background: Rectangle {
                            radius: 14
                            color: Design.glass(Theme.dark)
                            border.width: answerJsonEditor.activeFocus ? 2 : 1
                            border.color: answerJsonEditor.activeFocus ? Design.accentBlue(Theme.dark)
                                                                        : Design.hairline(Theme.dark)
                        }
                    }
                    CheckBox {
                        id: advancedQuestionEditor
                        objectName: "advancedQuestionJsonToggle"
                        text: qsTr("Edit complete source JSON (advanced)")
                        Accessible.name: text
                    }
                    TextArea {
                        id: questionJsonEditor
                        objectName: "questionJsonEditor"
                        Layout.fillWidth: true
                        Layout.preferredHeight: 330
                        visible: advancedQuestionEditor.checked
                        selectByMouse: true
                        wrapMode: TextEdit.WrapAnywhere
                        font.family: "monospace"
                        font.pixelSize: 12
                        color: Theme.ink
                        Accessible.name: qsTr("Complete question source JSON")
                        background: Rectangle {
                            radius: 14
                            color: Design.glass(Theme.dark)
                            border.width: questionJsonEditor.activeFocus ? 2 : 1
                            border.color: questionJsonEditor.activeFocus ? Design.accentBlue(Theme.dark)
                                                                          : Design.hairline(Theme.dark)
                        }
                    }
                }
            }
            Text {
                objectName: "questionEditError"
                Layout.fillWidth: true
                visible: root.editError.length > 0
                text: root.editError
                color: Design.negative(Theme.dark)
                font.pixelSize: 12
                wrapMode: Text.WordWrap
                textFormat: Text.PlainText
            }
            RowLayout {
                Layout.fillWidth: true
                Action {
                    objectName: "useCurrentQuestionVersion"
                    text: qsTr("Reload latest")
                    emphasized: false
                    enabled: detail.sourceJson !== undefined && !bank.busy
                    onClicked: root.useCurrentVersion()
                }
                Item { Layout.fillWidth: true }
                Action {
                    objectName: "cancelQuestionEdit"
                    text: qsTr("Cancel")
                    emphasized: false
                    onClicked: editQuestionDialog.close()
                }
                Action {
                    objectName: "saveQuestionRevision"
                    text: qsTr("Save revision")
                    enabled: !bank.busy && root.editingRowId.length > 0
                    onClicked: root.saveQuestion()
                }
            }
        }
    }

    ModalDialog {
        id: revisionDialog
        objectName: "questionRevisionDialog"
        modal: true
        title: qsTr("Revision history")
        width: Math.min(640, root.width - 40)
        standardButtons: Dialog.NoButton
        onOpened: revisionList.currentIndex = bank.revisionHistory.length - 1

        ColumnLayout {
            width: parent.width
            spacing: 10
            Text {
                Layout.fillWidth: true
                text: bank.busy ? qsTr("Loading revisions…")
                     : bank.revisionHistory.length === 0 ? qsTr("No revision history is available yet.")
                     : qsTr("Choose a previous source value to review or edit. Restoring it creates a new revision.")
                color: Design.muted(Theme.dark)
                font.pixelSize: 13
                wrapMode: Text.WordWrap
            }
            ListView {
                id: revisionList
                objectName: "questionRevisionList"
                Layout.fillWidth: true
                Layout.preferredHeight: 126
                clip: true
                spacing: 4
                model: bank.revisionHistory
                delegate: Rectangle {
                    required property int index
                    required property var modelData
                    objectName: "questionRevision-" + index
                    width: revisionList.width
                    height: 40
                    radius: 10
                    color: revisionList.currentIndex === index ? Design.selected(Theme.dark)
                                                                 : Design.glass(Theme.dark)
                    Text {
                        anchors.fill: parent
                        anchors.leftMargin: 12
                        verticalAlignment: Text.AlignVCenter
                        text: qsTr("Revision %1").arg(modelData.revision)
                        color: Theme.ink
                        font.pixelSize: 13
                    }
                    TapHandler { onTapped: revisionList.currentIndex = index }
                }
                ScrollBar.vertical: ScrollBar {}
            }
            TextArea {
                objectName: "questionRevisionSource"
                Layout.fillWidth: true
                Layout.preferredHeight: 260
                readOnly: true
                wrapMode: TextEdit.WrapAnywhere
                text: root.selectedRevision ? root.selectedRevision.sourceJson : ""
                color: Theme.ink
                font.family: "monospace"
                font.pixelSize: 11
                selectByMouse: true
                Accessible.name: qsTr("Selected question revision source")
                background: Rectangle {
                    radius: 14
                    color: Design.glass(Theme.dark)
                    border.width: 1
                    border.color: Design.hairline(Theme.dark)
                }
            }
            RowLayout {
                Layout.fillWidth: true
                Item { Layout.fillWidth: true }
                Action {
                    objectName: "closeQuestionRevision"
                    text: qsTr("Close")
                    emphasized: false
                    onClicked: revisionDialog.close()
                }
                Action {
                    objectName: "editSelectedRevision"
                    text: qsTr("Edit this version")
                    enabled: root.selectedRevision !== null && !detail.deleted
                    onClicked: {
                        var selected = root.selectedRevision
                        revisionDialog.close()
                        root.openEditor(detail.rowId, detail.revision, selected["sourceJson"], true)
                    }
                }
            }
        }
    }

    ModalDialog {
        id: visibilityDialog
        objectName: "questionTrashConfirmation"
        modal: true
        title: qsTr("Move question to trash?")
        standardButtons: Dialog.NoButton
        width: Math.min(460, root.width - 40)
        ColumnLayout {
            width: parent.width
            spacing: 12
            Text {
                Layout.fillWidth: true
                text: qsTr("This hides the question from active browsing, exports and future selection. Its revisions, history and collection membership remain in this workspace; you can restore it later from Trash.")
                color: Theme.ink
                font.pixelSize: 14
                wrapMode: Text.WordWrap
            }
            RowLayout {
                Layout.fillWidth: true
                Item { Layout.fillWidth: true }
                Action {
                    text: qsTr("Cancel")
                    emphasized: false
                    onClicked: visibilityDialog.close()
                }
                Action {
                    objectName: "confirmQuestionTrash"
                    text: qsTr("Move to trash")
                    onClicked: root.changeVisibility(true)
                }
            }
        }
    }
}
