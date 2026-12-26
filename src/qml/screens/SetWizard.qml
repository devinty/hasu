import QtQuick
import QtQuick.Controls
import QtQuick.Window
import QtQuick.Layouts
import Hasu.Motion 1.0
import "../Design.js" as Design
import "../components"

Item {
    id: root
    objectName: "setWizardRoot"
    property var nav: null
    property string screenName: "setWizard"
    property var initialPayload: null

    property int step: 0
    readonly property int stepCount: 4
    readonly property bool portable: initialPayload !== null && initialPayload.format !== undefined
    readonly property int indicatorStep: portable ? 0 : step
    readonly property int indicatorCount: portable ? 1 : stepCount
    readonly property bool balanced: balancedToggle.checked
    property string name: ""

    property int count: 10
    property bool adaptive: false
    property string examFilter: ""
    property string sectionFilter: ""
    property string topicFilter: ""
    property var selectedTypes: []
    property string mode: "equal"
    property var previewCounts: []
    property string previewError: ""
    property var previewJobId: 0
    property bool previewPending: false
    property var saveJobId: 0
    property bool saveForPractice: false
    property var pendingPayload: null

    readonly property var typeOptions: [
        { key: "choice", label: "Multiple choice" },
        { key: "truefalse", label: "True or false" },
        { key: "numerical", label: "Numerical" },
        { key: "fill", label: "Fill in" },
        { key: "descriptive", label: "Descriptive" }
    ]

    Component.onCompleted: loadInitial()

    Connections {
        target: sets
        function onAllocationFinished(jobId, ok, counts, error) {
            if (jobId !== root.previewJobId)
                return
            root.previewJobId = 0
            root.previewPending = false
            if (!ok) {
                root.previewError = error
                return
            }
            var list = root.groups()
            var rows = []
            for (var i = 0; i < list.length; i++)
                rows.push({ name: list[i].section, count: counts[i] })
            root.previewCounts = rows
        }
        function onSaveFinished(jobId, result) {
            if (jobId !== root.saveJobId)
                return
            root.saveJobId = 0
            if (!result.ok) {
                root.pendingPayload = null
                nav.notify(result.error || sets.error)
                return
            }
            var payload = root.pendingPayload
            root.pendingPayload = null
            payload.id = result.id
            if (root.saveForPractice) {
                nav.push("examSetup", { profilePayload: payload })
            } else {
                nav.showRoot("sets")
                nav.notify(qsTr("Exam profile saved."))
            }
        }
    }

    function loadInitial() {
        if (initialPayload === null || initialPayload === undefined) {
            count = Math.min(count, maximumCount())
            return
        }
        name = initialPayload.name !== undefined ? initialPayload.name : ""
        count = initialPayload.count !== undefined ? initialPayload.count : 10
        adaptive = initialPayload.adaptive === true
        examFilter = initialPayload.exam !== undefined ? initialPayload.exam : ""
        sectionFilter = initialPayload.section !== undefined ? initialPayload.section : ""
        topicFilter = initialPayload.topic !== undefined ? initialPayload.topic : ""
        selectedTypes = initialPayload.types !== undefined ? initialPayload.types.slice() : []
        mode = initialPayload.mode !== undefined ? initialPayload.mode : "equal"
        balancedToggle.checked = initialPayload.groups !== undefined && initialPayload.groups.length > 0
        // A portable profile carries a fixed domain/module/marking structure.
        // Only its name and count are editable here, so land on that stage
        // instead of showing controls whose changes would be discarded.
        if (portable)
            step = 3
        refreshPreview()
    }

    function summaryDetail() {
        if (portable)
            return qsTr("Domain, module and marking rules travel with the profile unchanged.")
        var parts = []
        parts.push(selectedTypes.length === 0 ? qsTr("All response types") : selectedTypes.join(", "))
        if (adaptive)
            parts.push(qsTr("Adaptive order"))
        if (balanced && bank.sections.length > 0)
            parts.push(qsTr("Balanced across %1 sections").arg(bank.sections.length))
        else
            parts.push(qsTr("Whole filtered bank"))
        return parts.join(" · ")
    }

    function portableDescription() {
        var domains = initialPayload && initialPayload.domains !== undefined
                ? initialPayload.domains.length : 0
        var types = initialPayload && initialPayload.types !== undefined
                ? initialPayload.types.join(", ") : ""
        var parts = [qsTr("%1 question(s)").arg(count)]
        if (domains > 0)
            parts.push(qsTr("%1 domain(s)").arg(domains))
        if (types.length > 0)
            parts.push(types)
        return parts.join(" · ")
    }

    function maximumCount() {
        return Math.max(1, Math.min(10000, bank.count))
    }

    function setCount(value) {
        count = Math.max(1, Math.min(maximumCount(), Math.round(value)))
        refreshPreview()
    }

    function toggleType(type) {
        var next = selectedTypes.slice()
        var at = next.indexOf(type)
        if (at >= 0)
            next.splice(at, 1)
        else
            next.push(type)
        selectedTypes = next
    }

    function groups() {
        if (!balanced || bank.sections.length === 0)
            return []
        var list = []
        for (var i = 0; i < bank.sections.length; i++)
            list.push({ section: bank.sections[i], weight: 1 })
        return list
    }

    function scopeLabel() {
        var parts = []
        if (examFilter.length > 0) parts.push(examFilter)
        if (sectionFilter.length > 0) parts.push(sectionFilter)
        if (topicFilter.length > 0) parts.push(topicFilter)
        return parts.length > 0 ? parts.join(" · ") : qsTr("Whole bank")
    }

    function refreshPreview() {
        sets.cancelAllocation()
        previewJobId = 0
        previewPending = false
        previewCounts = []
        previewError = ""
        var list = groups()
        if (list.length === 0 || count <= 0)
            return
        previewJobId = sets.previewAllocation(count, mode, list)
        previewPending = previewJobId !== 0
        if (!previewPending)
            previewError = sets.error
    }

    function buildPayload() {
        var object = {}
        if (portable) {
            for (var key in initialPayload)
                object[key] = initialPayload[key]
            object.name = name
            object.count = count
            return object
        }
        if (initialPayload !== null && initialPayload !== undefined && initialPayload.id !== undefined)
            object.id = initialPayload.id
        object.name = name.length > 0 ? name : qsTr("Exam profile")
        object.count = count
        object.adaptive = adaptive
        if (selectedTypes.length > 0)
            object.types = selectedTypes
        if (examFilter.length > 0)
            object.exam = examFilter
        if (sectionFilter.length > 0)
            object.section = sectionFilter
        if (topicFilter.length > 0)
            object.topic = topicFilter
        var list = groups()
        if (list.length > 0) {
            object.groups = list
            object.mode = mode
        }
        return object
    }

    function save(practise) {
        if (name.trim().length === 0) {
            nav.notify(qsTr("Give this exam profile a name."))
            nameField.forceActiveFocus()
            return
        }
        var payload = buildPayload()
        if (saveJobId !== 0 || sets.busy) {
            nav.notify(qsTr("Wait for the current exam profile request to finish."))
            return
        }
        saveForPractice = practise
        pendingPayload = payload
        saveJobId = sets.save(payload)
        if (saveJobId === 0) {
            pendingPayload = null
            nav.notify(sets.error)
        }
    }

    ColumnLayout {
        anchors.fill: parent
        anchors.leftMargin: 40
        anchors.rightMargin: 40
        anchors.topMargin: 28
        anchors.bottomMargin: 104
        spacing: 14

        RowLayout {
            Layout.fillWidth: true
            spacing: 14

            Action {
                emphasized: false
                text: qsTr("Back")
                onClicked: {
                    if (root.step > 0 && !root.portable)
                        root.step -= 1
                    else
                        nav.back()
                }
            }
            ColumnLayout {
                spacing: 2
                Text {
                    text: qsTr("EXAM PROFILES")
                    color: Design.muted(Theme.dark)
                    font.pixelSize: 11
                    font.weight: Font.DemiBold
                    font.letterSpacing: 1.6
                }
                Text {
                    text: root.portable ? qsTr("Edit portable profile") : qsTr("Four steps to a profile")
                    color: Theme.ink
                    font.pixelSize: 26
                    font.weight: Font.Bold
                }
            }
            Item { Layout.fillWidth: true }
            Repeater {
                model: root.indicatorCount
                Rectangle {
                    required property int index
                    width: index === root.indicatorStep ? 34 : 10
                    height: 10
                    radius: 5
                    color: index <= root.indicatorStep ? Design.accentViolet(Theme.dark)
                                                       : Design.hairline(Theme.dark)
                    Behavior on width {
                        enabled: !Theme.reducedMotion
                        Spring {}
                    }
                }
            }
        }

        Surface {
            Layout.fillWidth: true
            Layout.fillHeight: true

            StackLayout {
                anchors.fill: parent
                currentIndex: root.step

                // Stage 1 — scope
                ColumnLayout {
                    spacing: 16

                    Text {
                        text: qsTr("STEP 1 · SCOPE")
                        color: Design.muted(Theme.dark)
                        font.pixelSize: 11
                        font.weight: Font.DemiBold
                        font.letterSpacing: 1.6
                    }
                    Text {
                        Layout.fillWidth: true
                        text: qsTr("Which part of your bank?")
                        color: Theme.ink
                        font.pixelSize: 32
                        font.weight: Font.Bold
                    }
                    Text {
                        Layout.fillWidth: true
                        text: qsTr("Filters use the exact labels already stored in your questions. Leave a row unfiltered to include the whole bank. Kernel decides which questions are eligible.")
                        color: Design.muted(Theme.dark)
                        font.pixelSize: 14
                        wrapMode: Text.WordWrap
                    }

                    ScrollView {
                        Layout.fillWidth: true
                        Layout.fillHeight: true
                        clip: true
                        ScrollBar.horizontal.policy: ScrollBar.AlwaysOff

                        ColumnLayout {
                            width: parent.width
                            spacing: 14

                            Text {
                                text: qsTr("Exam")
                                color: Theme.ink
                                font.pixelSize: 13
                                font.weight: Font.DemiBold
                            }
                            Flow {
                                Layout.fillWidth: true
                                spacing: 6
                                Chip {
                                    interactive: true
                                    text: qsTr("Any exam")
                                    tint: root.examFilter.length === 0 ? Design.accentBlue(Theme.dark)
                                                                       : Design.muted(Theme.dark)
                                    fill: root.examFilter.length === 0 ? Design.accentBlueSoft(Theme.dark)
                                                                       : "transparent"
                                    onTapped: root.examFilter = ""
                                }
                                Repeater {
                                    model: bank.exams
                                    delegate: Chip {
                                        required property string modelData
                                        interactive: true
                                        text: modelData
                                        tint: root.examFilter === modelData ? Design.accentBlue(Theme.dark)
                                                                            : Design.muted(Theme.dark)
                                        fill: root.examFilter === modelData ? Design.accentBlueSoft(Theme.dark)
                                                                            : "transparent"
                                        onTapped: root.examFilter = root.examFilter === modelData ? "" : modelData
                                    }
                                }
                            }

                            Text {
                                text: qsTr("Section")
                                color: Theme.ink
                                font.pixelSize: 13
                                font.weight: Font.DemiBold
                            }
                            Flow {
                                Layout.fillWidth: true
                                spacing: 6
                                Chip {
                                    interactive: true
                                    text: qsTr("Any section")
                                    tint: root.sectionFilter.length === 0 ? Design.accentBlue(Theme.dark)
                                                                          : Design.muted(Theme.dark)
                                    fill: root.sectionFilter.length === 0 ? Design.accentBlueSoft(Theme.dark)
                                                                          : "transparent"
                                    onTapped: root.sectionFilter = ""
                                }
                                Repeater {
                                    model: bank.sections
                                    delegate: Chip {
                                        required property string modelData
                                        interactive: true
                                        text: modelData
                                        tint: root.sectionFilter === modelData ? Design.accentBlue(Theme.dark)
                                                                               : Design.muted(Theme.dark)
                                        fill: root.sectionFilter === modelData ? Design.accentBlueSoft(Theme.dark)
                                                                               : "transparent"
                                        onTapped: root.sectionFilter = root.sectionFilter === modelData ? "" : modelData
                                    }
                                }
                            }

                            Text {
                                text: qsTr("Topic")
                                color: Theme.ink
                                font.pixelSize: 13
                                font.weight: Font.DemiBold
                            }
                            Flow {
                                Layout.fillWidth: true
                                spacing: 6
                                Chip {
                                    interactive: true
                                    text: qsTr("Any topic")
                                    tint: root.topicFilter.length === 0 ? Design.accentBlue(Theme.dark)
                                                                        : Design.muted(Theme.dark)
                                    fill: root.topicFilter.length === 0 ? Design.accentBlueSoft(Theme.dark)
                                                                        : "transparent"
                                    onTapped: root.topicFilter = ""
                                }
                                Repeater {
                                    model: bank.topics
                                    delegate: Chip {
                                        required property string modelData
                                        interactive: true
                                        text: modelData
                                        tint: root.topicFilter === modelData ? Design.accentBlue(Theme.dark)
                                                                             : Design.muted(Theme.dark)
                                        fill: root.topicFilter === modelData ? Design.accentBlueSoft(Theme.dark)
                                                                             : "transparent"
                                        onTapped: root.topicFilter = root.topicFilter === modelData ? "" : modelData
                                    }
                                }
                            }
                        }
                    }
                }

                // Stage 2 — size and types
                ColumnLayout {
                    spacing: 14

                    Text {
                        text: qsTr("STEP 2 · SIZE")
                        color: Design.muted(Theme.dark)
                        font.pixelSize: 11
                        font.weight: Font.DemiBold
                        font.letterSpacing: 1.6
                    }
                    Text {
                        Layout.fillWidth: true
                        text: qsTr("How much, and which response types?")
                        color: Theme.ink
                        font.pixelSize: 32
                        font.weight: Font.Bold
                    }

                    RowLayout {
                        Layout.fillWidth: true
                        spacing: 18

                        Surface {
                            Layout.fillWidth: true
                            Layout.preferredHeight: 180
                            ColumnLayout {
                                anchors.fill: parent
                                spacing: 8
                                Text {
                                    text: qsTr("QUESTION COUNT")
                                    color: Design.muted(Theme.dark)
                                    font.pixelSize: 11
                                    font.weight: Font.DemiBold
                                    font.letterSpacing: 1.4
                                }
                                RowLayout {
                                    spacing: 12
                                    Action {
                                        emphasized: false
                                        text: "−"
                                        implicitWidth: 48
                                        implicitHeight: 42
                                        enabled: root.count > 1
                                        onClicked: root.setCount(root.count - 1)
                                    }
                                    Text {
                                        Layout.preferredWidth: 84
                                        text: root.count
                                        color: Theme.ink
                                        font.pixelSize: 44
                                        font.weight: Font.Bold
                                        horizontalAlignment: Text.AlignHCenter
                                    }
                                    Action {
                                        emphasized: false
                                        text: "+"
                                        implicitWidth: 48
                                        implicitHeight: 42
                                        enabled: root.count < root.maximumCount()
                                        onClicked: root.setCount(root.count + 1)
                                    }
                                }
                                Slider {
                                    Layout.fillWidth: true
                                    from: 1
                                    to: root.maximumCount()
                                    stepSize: 1
                                    value: root.count
                                    onMoved: root.setCount(value)
                                    Accessible.name: qsTr("Question count")
                                }
                                Text {
                                    text: qsTr("%1 question(s) in the bank right now").arg(bank.count)
                                    color: Design.faint(Theme.dark)
                                    font.pixelSize: 11
                                }
                            }
                        }

                        Surface {
                            Layout.fillWidth: true
                            Layout.preferredHeight: 180
                            ColumnLayout {
                                anchors.fill: parent
                                spacing: 8
                                Text {
                                    text: qsTr("ORDER")
                                    color: Design.muted(Theme.dark)
                                    font.pixelSize: 11
                                    font.weight: Font.DemiBold
                                    font.letterSpacing: 1.4
                                }
                                RowLayout {
                                    Layout.fillWidth: true
                                    spacing: 12
                                    ColumnLayout {
                                        Layout.fillWidth: true
                                        spacing: 2
                                        Text {
                                            text: qsTr("Adaptive order")
                                            color: Theme.ink
                                            font.pixelSize: 15
                                            font.weight: Font.DemiBold
                                        }
                                        Text {
                                            Layout.fillWidth: true
                                            text: qsTr("Kernel prioritises recent mistakes, then unseen questions.")
                                            color: Design.muted(Theme.dark)
                                            font.pixelSize: 12
                                            wrapMode: Text.WordWrap
                                        }
                                    }
                                    Toggle {
                                        checked: root.adaptive
                                        onToggled: root.adaptive = checked
                                        accessibleName: qsTr("Adaptive order")
                                    }
                                }
                                Item { Layout.fillHeight: true }
                                Text {
                                    Layout.fillWidth: true
                                    text: qsTr("Ordering never changes which questions Kernel considers eligible.")
                                    color: Design.faint(Theme.dark)
                                    font.pixelSize: 11
                                    wrapMode: Text.WordWrap
                                }
                            }
                        }
                    }

                    Text {
                        text: qsTr("RESPONSE TYPES")
                        color: Design.muted(Theme.dark)
                        font.pixelSize: 11
                        font.weight: Font.DemiBold
                        font.letterSpacing: 1.4
                    }
                    Flow {
                        Layout.fillWidth: true
                        spacing: 8
                        Repeater {
                            model: root.typeOptions
                            delegate: Chip {
                                required property var modelData
                                interactive: true
                                text: modelData.label
                                tint: root.selectedTypes.indexOf(modelData.key) >= 0 ? Design.accentBlue(Theme.dark)
                                                                                    : Design.muted(Theme.dark)
                                fill: root.selectedTypes.indexOf(modelData.key) >= 0 ? Design.accentBlueSoft(Theme.dark)
                                                                                     : "transparent"
                                onTapped: root.toggleType(modelData.key)
                            }
                        }
                    }
                    Text {
                        Layout.fillWidth: true
                        text: root.selectedTypes.length === 0
                              ? qsTr("No type selected means every supported type is eligible.")
                              : qsTr("%1 of 5 response types selected.").arg(root.selectedTypes.length)
                        color: Design.faint(Theme.dark)
                        font.pixelSize: 12
                    }
                    Item { Layout.fillHeight: true }
                }

                // Stage 3 — balance
                ColumnLayout {
                    spacing: 14

                    Text {
                        text: qsTr("STEP 3 · BALANCE")
                        color: Design.muted(Theme.dark)
                        font.pixelSize: 11
                        font.weight: Font.DemiBold
                        font.letterSpacing: 1.6
                    }
                    Text {
                        Layout.fillWidth: true
                        text: qsTr("Spread questions across sections?")
                        color: Theme.ink
                        font.pixelSize: 32
                        font.weight: Font.Bold
                    }
                    Text {
                        Layout.fillWidth: true
                        text: qsTr("Kernel's blueprint allocator divides the count. Desktop previews the requested split; Kernel still verifies that each section can supply its share.")
                        color: Design.muted(Theme.dark)
                        font.pixelSize: 14
                        wrapMode: Text.WordWrap
                    }

                    Rectangle {
                        Layout.fillWidth: true
                        implicitHeight: 70
                        radius: 16
                        color: Design.glass(Theme.dark)
                        border.width: 1
                        border.color: Design.hairline(Theme.dark)
                        RowLayout {
                            anchors.fill: parent
                            anchors.leftMargin: 16
                            anchors.rightMargin: 16
                            spacing: 16
                            ColumnLayout {
                                Layout.fillWidth: true
                                spacing: 2
                                Text {
                                    text: qsTr("Balance across sections")
                                    color: Theme.ink
                                    font.pixelSize: 15
                                    font.weight: Font.DemiBold
                                }
                                Text {
                                    text: bank.sections.length > 0
                                          ? qsTr("%1 section labels found").arg(bank.sections.length)
                                          : qsTr("No section labels in this bank")
                                    color: Design.muted(Theme.dark)
                                    font.pixelSize: 12
                                }
                            }
                            Toggle {
                                id: balancedToggle
                                checked: false
                                enabled: bank.sections.length > 0
                                onToggled: root.refreshPreview()
                                accessibleName: qsTr("Balance across sections")
                            }
                        }
                    }

                    RowLayout {
                        Layout.fillWidth: true
                        spacing: 8
                        visible: balancedToggle.checked
                        Action {
                            text: qsTr("Even split")
                            emphasized: root.mode === "equal"
                            onClicked: {
                                root.mode = "equal"
                                root.refreshPreview()
                            }
                        }
                        Text {
                            Layout.fillWidth: true
                            text: qsTr("Every group asks for an equal share; remainders go to earlier groups.")
                            color: Design.faint(Theme.dark)
                            font.pixelSize: 12
                            wrapMode: Text.WordWrap
                        }
                    }

                    ListView {
                        id: previewList
                        Layout.fillWidth: true
                        Layout.fillHeight: true
                        clip: true
                        spacing: 6
                        model: root.previewCounts
                        visible: root.previewCounts.length > 0

                        delegate: Rectangle {
                            required property var modelData
                            width: previewList.width
                            height: 52
                            radius: 13
                            color: Design.glass(Theme.dark)
                            border.width: 1
                            border.color: Design.hairline(Theme.dark)
                            RowLayout {
                                anchors.fill: parent
                                anchors.leftMargin: 14
                                anchors.rightMargin: 14
                                spacing: 12
                                Text {
                                    Layout.fillWidth: true
                                    text: modelData.name.length > 0 ? modelData.name : qsTr("Unassigned")
                                    color: Theme.ink
                                    font.pixelSize: 14
                                    elide: Text.ElideRight
                                }
                                Text {
                                    text: qsTr("%1 question(s)").arg(modelData.count)
                                    color: Design.accentViolet(Theme.dark)
                                    font.pixelSize: 13
                                    font.weight: Font.DemiBold
                                }
                            }
                        }
                    }

                    Text {
                        Layout.fillWidth: true
                        visible: root.previewPending
                        text: qsTr("Calculating allocation…")
                        color: Design.muted(Theme.dark)
                        font.pixelSize: 13
                    }

                    Text {
                        Layout.fillWidth: true
                        visible: root.previewCounts.length === 0 && !root.previewPending
                                 && root.previewError.length === 0
                        text: balancedToggle.checked
                              ? qsTr("Preview will appear when the bank has section labels.")
                              : qsTr("Kernel draws the requested count from the whole filtered bank.")
                        color: Design.muted(Theme.dark)
                        font.pixelSize: 14
                        wrapMode: Text.WordWrap
                    }
                    Text {
                        Layout.fillWidth: true
                        visible: root.previewError.length > 0
                        text: root.previewError
                        color: Design.negative(Theme.dark)
                        font.pixelSize: 13
                        wrapMode: Text.WordWrap
                    }
                    Item { Layout.fillHeight: true }
                }

                // Stage 4 — name
                ColumnLayout {
                    spacing: 14

                    Text {
                        text: root.portable ? qsTr("PORTABLE PROFILE") : qsTr("STEP 4 · NAME")
                        color: Design.muted(Theme.dark)
                        font.pixelSize: 11
                        font.weight: Font.DemiBold
                        font.letterSpacing: 1.6
                    }
                    Text {
                        Layout.fillWidth: true
                        text: root.portable ? qsTr("Rename and resize this profile")
                                            : qsTr("Save this profile")
                        color: Theme.ink
                        font.pixelSize: 32
                        font.weight: Font.Bold
                    }

                    Field {
                        id: nameField
                        objectName: "setName"
                        Layout.fillWidth: true
                        Layout.maximumWidth: 620
                        label: qsTr("Exam profile name")
                        placeholderText: qsTr("e.g. Weekend mixed review")
                        text: root.name
                        onTextChanged: root.name = text
                    }

                    Surface {
                        Layout.fillWidth: true
                        Layout.preferredHeight: 200
                        ColumnLayout {
                            anchors.fill: parent
                            spacing: 8
                            Text {
                                text: qsTr("SUMMARY")
                                color: Design.muted(Theme.dark)
                                font.pixelSize: 11
                                font.weight: Font.DemiBold
                                font.letterSpacing: 1.4
                            }
                            Text {
                                text: root.portable
                                      ? root.portableDescription()
                                      : qsTr("%1 questions · %2").arg(root.count).arg(root.scopeLabel())
                                color: Theme.ink
                                font.pixelSize: 22
                                font.weight: Font.DemiBold
                                wrapMode: Text.WordWrap
                            }
                            Text {
                                Layout.fillWidth: true
                                text: root.summaryDetail()
                                color: Design.muted(Theme.dark)
                                font.pixelSize: 13
                                wrapMode: Text.WordWrap
                            }
                            Item { Layout.fillHeight: true }
                            Text {
                                Layout.fillWidth: true
                                text: root.portable
                                      ? qsTr("This is a portable profile. Name and count are updated; its domain, module and marking structure is preserved.")
                                      : qsTr("Kernel validates this configuration before saving. Nothing is uploaded.")
                                color: Design.faint(Theme.dark)
                                font.pixelSize: 11
                                wrapMode: Text.WordWrap
                            }
                        }
                    }
                    Item { Layout.fillHeight: true }
                }
            }
        }

        RowLayout {
            Layout.fillWidth: true
            spacing: 12
            Text {
                Layout.fillWidth: true
                text: workspace.open
                      ? qsTr("Workspace: %1").arg(workspace.path)
                      : qsTr("Open a workspace to save exam profiles.")
                color: Design.faint(Theme.dark)
                font.pixelSize: 12
                elide: Text.ElideLeft
                textFormat: Text.PlainText
            }
            Action {
                objectName: "wizardNext"
                text: root.step < root.stepCount - 1 ? qsTr("Continue") : qsTr("Save profile")
                enabled: workspace.open && !workspace.busy && !sets.busy && root.saveJobId === 0
                implicitWidth: 170
                onClicked: {
                    if (root.step < root.stepCount - 1) {
                        root.step += 1
                        if (root.step === 2)
                            root.refreshPreview()
                    } else {
                        root.save(false)
                    }
                }
            }
            Action {
                objectName: "wizardSavePractise"
                visible: root.step === root.stepCount - 1
                emphasized: false
                text: qsTr("Save & practise")
                enabled: workspace.open && !workspace.busy && !sets.busy && root.saveJobId === 0
                onClicked: root.save(true)
            }
        }
    }
}
