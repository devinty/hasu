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
    property string screenName: "examSetup"
    property var profilePayload: null

    property int count: 10
    property bool adaptive: false
    property string examFilter: ""
    property string sectionFilter: ""
    property string topicFilter: ""
    property var selectedTypes: []

    readonly property var typeOptions: [
        { key: "choice", label: "Multiple choice" },
        { key: "truefalse", label: "True or false" },
        { key: "numerical", label: "Numerical" },
        { key: "fill", label: "Fill in" },
        { key: "descriptive", label: "Descriptive" }
    ]

    Component.onCompleted: {
        if (profilePayload !== null && profilePayload !== undefined && profilePayload.count !== undefined)
            count = profilePayload.count
        else
            count = Math.min(count, maximumCount())
        refreshSets()
    }

    function refreshSets() {
        if (!sets.loaded)
            sets.reload()
    }

    function maximumCount() {
        return Math.max(1, Math.min(10000, bank.count))
    }

    function setCount(value) {
        count = Math.max(1, Math.min(maximumCount(), Math.round(value)))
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

    function useSet(payload) {
        profilePayload = payload
        if (payload.count !== undefined)
            count = payload.count
    }

    function useManual() {
        profilePayload = null
    }

    function typesLabel() {
        if (selectedTypes.length === 0)
            return qsTr("All response types")
        var names = []
        for (var i = 0; i < typeOptions.length; i++) {
            if (selectedTypes.indexOf(typeOptions[i].key) >= 0)
                names.push(typeOptions[i].label)
        }
        return names.join(", ")
    }

    function scopeLabel() {
        var parts = []
        if (examFilter.length > 0) parts.push(examFilter)
        if (sectionFilter.length > 0) parts.push(sectionFilter)
        if (topicFilter.length > 0) parts.push(topicFilter)
        return parts.length > 0 ? parts.join(" · ") : qsTr("Whole bank")
    }

    function start() {
        if (exam.active) {
            nav.push("exam")
            return
        }
        var settings = {}
        if (profilePayload !== null && profilePayload !== undefined && profilePayload.id !== undefined) {
            settings.profile = profilePayload.id
        } else {
            settings.count = count
            settings.adaptive = adaptive
            if (selectedTypes.length > 0)
                settings.types = selectedTypes
            if (examFilter.length > 0)
                settings.exam = examFilter
            if (sectionFilter.length > 0)
                settings.section = sectionFilter
            if (topicFilter.length > 0)
                settings.topic = topicFilter
        }
        exam.configure(settings)
        exam.start()
    }

    ColumnLayout {
        anchors.fill: parent
        anchors.leftMargin: 32
        anchors.rightMargin: 32
        anchors.topMargin: 28
        anchors.bottomMargin: 104
        spacing: 14

        RowLayout {
            Layout.fillWidth: true
            spacing: 14

            Action {
                emphasized: false
                text: qsTr("Back")
                onClicked: nav.back()
            }
            ColumnLayout {
                spacing: 2
                Text {
                    text: qsTr("EXAMINATION")
                    color: Design.muted(Theme.dark)
                    font.pixelSize: 11
                    font.weight: Font.DemiBold
                    font.letterSpacing: 1.6
                }
                Text {
                    text: exam.active ? qsTr("Resume or start fresh") : qsTr("Configure this attempt")
                    color: Theme.ink
                    font.pixelSize: 28
                    font.weight: Font.Bold
                }
            }
            Item { Layout.fillWidth: true }
            Chip {
                text: qsTr("%1 in bank").arg(bank.count)
                tint: Design.accentBlue(Theme.dark)
            }
        }

        RowLayout {
            Layout.fillWidth: true
            Layout.fillHeight: true
            spacing: 16

            Surface {
                objectName: "examOptionsSurface"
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
                        spacing: 16

                        Rectangle {
                            Layout.fillWidth: true
                            implicitHeight: exam.active ? 92 : 0
                            visible: exam.active
                            radius: 16
                            color: Design.accentBlueSoft(Theme.dark)
                            border.width: 1
                            border.color: Design.accentBlue(Theme.dark)
                            RowLayout {
                                anchors.fill: parent
                                anchors.leftMargin: 16
                                anchors.rightMargin: 16
                                spacing: 14
                                ColumnLayout {
                                    Layout.fillWidth: true
                                    spacing: 2
                                    Text {
                                        text: qsTr("An examination is in progress")
                                        color: Theme.ink
                                        font.pixelSize: 15
                                        font.weight: Font.DemiBold
                                    }
                                    Text {
                                        text: qsTr("%1 of %2 answered · %3")
                                              .arg(exam.answeredCount).arg(exam.total).arg(exam.settingsSummary)
                                        color: Design.muted(Theme.dark)
                                        font.pixelSize: 12
                                    }
                                }
                                Action {
                                    text: qsTr("Resume")
                                    onClicked: nav.push("exam")
                                }
                            }
                        }

                        ColumnLayout {
                            Layout.fillWidth: true
                            spacing: 4
                            visible: profilePayload !== null && profilePayload !== undefined
                            Text {
                                text: qsTr("SAVED EXAM PROFILE")
                                color: Design.muted(Theme.dark)
                                font.pixelSize: 11
                                font.weight: Font.DemiBold
                                font.letterSpacing: 1.4
                            }
                            Text {
                                text: profilePayload !== null && profilePayload.name !== undefined
                                      ? profilePayload.name : qsTr("Saved configuration")
                                color: Theme.ink
                                font.pixelSize: 24
                                font.weight: Font.Bold
                                textFormat: Text.PlainText
                            }
                            Text {
                                Layout.fillWidth: true
                                text: profilePayload !== null && profilePayload.summary !== undefined
                                      ? profilePayload.summary
                                      : qsTr("Kernel will load the saved configuration by id when this attempt starts.")
                                color: Design.muted(Theme.dark)
                                font.pixelSize: 13
                                wrapMode: Text.WordWrap
                            }
                            Action {
                                emphasized: false
                                text: qsTr("Configure manually instead")
                                onClicked: root.useManual()
                            }
                        }

                        ColumnLayout {
                            Layout.fillWidth: true
                            spacing: 12
                            visible: profilePayload === null || profilePayload === undefined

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
                                    implicitWidth: 46
                                    implicitHeight: 40
                                    enabled: root.count > 1
                                    onClicked: root.setCount(root.count - 1)
                                }
                                Text {
                                    Layout.preferredWidth: 76
                                    text: root.count
                                    color: Theme.ink
                                    font.pixelSize: 40
                                    font.weight: Font.Bold
                                    horizontalAlignment: Text.AlignHCenter
                                }
                                Action {
                                    emphasized: false
                                    text: "+"
                                    implicitWidth: 46
                                    implicitHeight: 40
                                    enabled: root.count < root.maximumCount()
                                    onClicked: root.setCount(root.count + 1)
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
                            }

                            RowLayout {
                                Layout.fillWidth: true
                                Layout.topMargin: 6
                                spacing: 12
                                ColumnLayout {
                                    Layout.fillWidth: true
                                    spacing: 2
                                    Text {
                                        text: qsTr("Adaptive order")
                                        color: Theme.ink
                                        font.pixelSize: 14
                                        font.weight: Font.DemiBold
                                    }
                                    Text {
                                        text: qsTr("Mistakes first, then unseen, then recent correct.")
                                        color: Design.muted(Theme.dark)
                                        font.pixelSize: 12
                                    }
                                }
                                Toggle {
                                    checked: root.adaptive
                                    onToggled: root.adaptive = checked
                                    accessibleName: qsTr("Adaptive order")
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
                                spacing: 6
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
                                text: qsTr("SCOPE")
                                color: Design.muted(Theme.dark)
                                font.pixelSize: 11
                                font.weight: Font.DemiBold
                                font.letterSpacing: 1.4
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

                        ColumnLayout {
                            Layout.fillWidth: true
                            spacing: 8
                            visible: sets.count > 0 && (profilePayload === null || profilePayload === undefined)
                            Text {
                                text: qsTr("OR USE A SAVED EXAM PROFILE")
                                color: Design.muted(Theme.dark)
                                font.pixelSize: 11
                                font.weight: Font.DemiBold
                                font.letterSpacing: 1.4
                            }
                            Flow {
                                Layout.fillWidth: true
                                spacing: 6
                                Repeater {
                                    model: sets
                                    delegate: Chip {
                                        required property string name
                                        required property var payload
                                        interactive: true
                                        text: name
                                        tint: Design.accentViolet(Theme.dark)
                                        onTapped: root.useSet(payload)
                                    }
                                }
                            }
                        }
                    }
                }
            }

            Surface {
                objectName: "examSummarySurface"
                Layout.preferredWidth: 350
                Layout.minimumWidth: 0
                Layout.fillHeight: true

                ColumnLayout {
                    anchors.fill: parent
                    spacing: 10

                    Text {
                        text: qsTr("ATTEMPT SUMMARY")
                        color: Design.muted(Theme.dark)
                        font.pixelSize: 11
                        font.weight: Font.DemiBold
                        font.letterSpacing: 1.4
                    }

                    Text {
                        Layout.fillWidth: true
                        text: profilePayload !== null && profilePayload !== undefined
                              ? (profilePayload.name !== undefined ? profilePayload.name : qsTr("Saved profile"))
                              : qsTr("%1 questions").arg(root.count)
                        color: Theme.ink
                        font.pixelSize: 26
                        font.weight: Font.Bold
                        wrapMode: Text.WordWrap
                    }

                    Rectangle {
                        Layout.fillWidth: true
                        height: 1
                        color: Design.hairline(Theme.dark)
                    }

                    Text {
                        Layout.fillWidth: true
                        text: profilePayload !== null && profilePayload !== undefined
                              ? qsTr("Scope, types and balance come from the saved blueprint.")
                              : root.scopeLabel()
                        color: Theme.ink
                        font.pixelSize: 13
                        wrapMode: Text.WordWrap
                        textFormat: Text.PlainText
                    }
                    Text {
                        Layout.fillWidth: true
                        text: profilePayload !== null && profilePayload !== undefined
                              ? qsTr("Kernel loads the profile by id.")
                              : root.typesLabel()
                        color: Design.muted(Theme.dark)
                        font.pixelSize: 12
                        wrapMode: Text.WordWrap
                    }
                    Text {
                        Layout.fillWidth: true
                        visible: profilePayload === null || profilePayload === undefined
                        text: root.adaptive ? qsTr("Adaptive order enabled") : qsTr("Bank order")
                        color: Design.faint(Theme.dark)
                        font.pixelSize: 12
                    }

                    Item { Layout.fillHeight: true }

                    Rectangle {
                        Layout.fillWidth: true
                        implicitHeight: 76
                        radius: 14
                        color: Design.glass(Theme.dark)
                        border.width: 1
                        border.color: Design.hairline(Theme.dark)
                        ColumnLayout {
                            anchors.fill: parent
                            anchors.margins: 12
                            spacing: 2
                            Text {
                                text: qsTr("NO TIMER · NO ANSWER KEY")
                                color: Design.muted(Theme.dark)
                                font.pixelSize: 10
                                font.weight: Font.DemiBold
                                font.letterSpacing: 1.2
                            }
                            Text {
                                Layout.fillWidth: true
                                text: qsTr("Kernel ABI 1 does not expose a time limit or reveal correct answers. Desktop shows only what Kernel returns.")
                                color: Design.faint(Theme.dark)
                                font.pixelSize: 11
                                wrapMode: Text.WordWrap
                            }
                        }
                    }

                    Text {
                        Layout.fillWidth: true
                        visible: exam.error.length > 0
                        text: exam.error
                        color: Design.negative(Theme.dark)
                        font.pixelSize: 12
                        wrapMode: Text.WordWrap
                        textFormat: Text.PlainText
                    }

                    Action {
                        objectName: "startExamination"
                        Layout.fillWidth: true
                        implicitHeight: 54
                        text: exam.busy ? qsTr("Preparing…")
                                        : exam.active ? qsTr("Resume examination")
                                                      : qsTr("Begin examination")
                        enabled: workspace.open && bank.count > 0 && !exam.busy
                        onClicked: {
                            if (exam.active)
                                nav.push("exam")
                            else
                                root.start()
                        }
                    }

                    Text {
                        Layout.fillWidth: true
                        visible: bank.count === 0
                        text: qsTr("Import questions before starting an examination.")
                        color: Design.warning(Theme.dark)
                        font.pixelSize: 12
                        wrapMode: Text.WordWrap
                    }
                }
            }
        }
    }
}
