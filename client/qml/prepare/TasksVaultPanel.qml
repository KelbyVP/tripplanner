pragma ComponentBehavior: Bound
import QtQuick
import TripPlanner.Skin
import TripPlanner.Prepare

Flickable {
    id: panel
    objectName: "tasksVaultPanel"
    contentWidth: width
    contentHeight: contentColumn.implicitHeight + 2 * Theme.pageMargin
    clip: true
    boundsBehavior: Flickable.StopAtBounds

    property string chosenDocType: "passport"

    Column {
        id: contentColumn
        readonly property real colWidth: Math.min(panel.width, Theme.contentMaxWidth) - 2 * Theme.pageMargin
        x: Math.round((panel.width - colWidth) / 2)
        y: Theme.pageMargin
        width: colWidth
        spacing: 12

        // Task Inbox header + draining bar
        Item {
            width: parent.width
            height: Math.max(28, Math.ceil(Theme.sp(22)))

            Text {
                anchors.left: parent.left
                anchors.verticalCenter: parent.verticalCenter
                text: Prepare.tasksHeaderLabel
                color: Skin.ink
                font.family: Skin.fontSans
                font.pixelSize: Theme.sp(16)
                font.bold: true
            }

            Text {
                objectName: "taskProgressText"
                anchors.right: parent.right
                anchors.verticalCenter: parent.verticalCenter
                text: Prepare.taskProgressLine
                color: Skin.muted
                font.family: Skin.fontSans
                font.pixelSize: Theme.sp(12)
            }
        }

        Rectangle {
            id: inboxTrack
            objectName: "taskDrainingTrack"
            width: parent.width
            height: 10
            radius: 5
            color: Skin.card
            border.color: Skin.rule
            border.width: 1

            Rectangle {
                objectName: "taskDrainingBar"
                anchors.left: parent.left
                anchors.top: parent.top
                anchors.bottom: parent.bottom
                anchors.margins: 1
                radius: 4
                width: Prepare.taskDrainingRatio * Math.max(0, inboxTrack.width - 2)
                color: Skin.luggageRoomy
            }
        }

        // Filter pills: all, mine, trip, watches, confirmed
        Flickable {
            width: parent.width
            height: Math.max(32, Math.ceil(Theme.sp(26)))
            contentWidth: filterRow.implicitWidth
            clip: true
            boundsBehavior: Flickable.StopAtBounds

            Row {
                id: filterRow
                spacing: 6

                Repeater {
                    model: Prepare.taskFilterOptions
                    delegate: Rectangle {
                        id: filterChip
                        required property var modelData
                        objectName: "taskFilter_" + String(filterChip.modelData.key)
                        width: filterLabel.implicitWidth + 16
                        height: Math.max(30, Math.ceil(Theme.sp(24)))
                        radius: 14
                        color: Prepare.taskFilter === String(filterChip.modelData.key)
                            ? Skin.tabChoiceOn : Skin.tabChoiceOff
                        border.color: Skin.rule
                        border.width: 1

                        Text {
                            id: filterLabel
                            anchors.centerIn: parent
                            text: String(filterChip.modelData.label)
                            color: Prepare.taskFilter === String(filterChip.modelData.key)
                                ? Skin.tabChoiceOnText : Skin.tabChoiceOffText
                            font.family: Skin.fontSans
                            font.pixelSize: Theme.sp(12)
                        }

                        MouseArea {
                            anchors.fill: parent
                            onClicked: Prepare.taskFilter = String(filterChip.modelData.key)
                        }
                    }
                }
            }
        }

        // Add task form
        Rectangle {
            width: parent.width
            height: addTaskCol.implicitHeight + 20
            radius: 8
            color: Skin.card
            border.color: Skin.rule
            border.width: 1

            Column {
                id: addTaskCol
                anchors.centerIn: parent
                width: parent.width - 20
                spacing: 8

                Rectangle {
                    width: parent.width
                    height: Math.max(32, Math.ceil(Theme.sp(26)))
                    radius: 6
                    color: Skin.kraft
                    border.color: Skin.rule
                    border.width: 1

                    Text {
                        anchors.left: parent.left
                        anchors.leftMargin: 8
                        anchors.verticalCenter: parent.verticalCenter
                        visible: taskTitleIn.text.length === 0
                        text: Prepare.taskTitlePlaceholder
                        color: Skin.muted
                        font.family: Skin.fontSans
                        font.pixelSize: Theme.sp(12)
                    }

                    TextInput {
                        id: taskTitleIn
                        objectName: "taskTitleInput"
                        anchors.fill: parent
                        anchors.leftMargin: 8
                        anchors.rightMargin: 8
                        verticalAlignment: TextInput.AlignVCenter
                        color: Skin.ink
                        font.family: Skin.fontSans
                        font.pixelSize: Theme.sp(13)
                        clip: true
                    }
                }

                Item {
                    width: parent.width
                    height: Math.max(32, Math.ceil(Theme.sp(26)))

                    Rectangle {
                        anchors.left: parent.left
                        anchors.top: parent.top
                        anchors.bottom: parent.bottom
                        width: (parent.width - 96) / 2
                        radius: 6
                        color: Skin.kraft
                        border.color: Skin.rule
                        border.width: 1

                        Text {
                            anchors.left: parent.left
                            anchors.leftMargin: 8
                            anchors.verticalCenter: parent.verticalCenter
                            visible: taskTravelerIn.text.length === 0
                            text: Prepare.taskTravelerPlaceholder
                            color: Skin.muted
                            font.family: Skin.fontSans
                            font.pixelSize: Theme.sp(12)
                        }

                        TextInput {
                            id: taskTravelerIn
                            objectName: "taskTravelerInput"
                            anchors.fill: parent
                            anchors.leftMargin: 8
                            anchors.rightMargin: 8
                            verticalAlignment: TextInput.AlignVCenter
                            color: Skin.ink
                            font.family: Skin.fontSans
                            font.pixelSize: Theme.sp(12)
                            clip: true
                        }
                    }

                    Rectangle {
                        anchors.left: parent.left
                        anchors.leftMargin: (parent.width - 96) / 2 + 6
                        anchors.right: addTaskBtn.left
                        anchors.rightMargin: 6
                        anchors.top: parent.top
                        anchors.bottom: parent.bottom
                        radius: 6
                        color: Skin.kraft
                        border.color: Skin.rule
                        border.width: 1

                        Text {
                            anchors.left: parent.left
                            anchors.leftMargin: 8
                            anchors.verticalCenter: parent.verticalCenter
                            visible: taskDateIn.text.length === 0
                            text: Prepare.taskDatePlaceholder
                            color: Skin.muted
                            font.family: Skin.fontSans
                            font.pixelSize: Theme.sp(11)
                        }

                        TextInput {
                            id: taskDateIn
                            objectName: "taskDateInput"
                            anchors.fill: parent
                            anchors.leftMargin: 8
                            anchors.rightMargin: 8
                            verticalAlignment: TextInput.AlignVCenter
                            color: Skin.ink
                            font.family: Skin.fontSans
                            font.pixelSize: Theme.sp(12)
                            clip: true
                        }
                    }

                    Rectangle {
                        id: addTaskBtn
                        objectName: "addTaskBtn"
                        anchors.right: parent.right
                        anchors.top: parent.top
                        anchors.bottom: parent.bottom
                        width: 82
                        radius: 6
                        color: Skin.actionButtonOn
                        border.color: Skin.rule
                        border.width: 1

                        Text {
                            anchors.centerIn: parent
                            text: Prepare.addTaskLabel
                            color: Skin.actionButtonOnText
                            font.family: Skin.fontSans
                            font.pixelSize: Theme.sp(11)
                            font.bold: true
                        }

                        MouseArea {
                            anchors.fill: parent
                            onClicked: {
                                if (taskTitleIn.text.trim().length > 0) {
                                    Prepare.addInboxTask(taskTitleIn.text, taskTravelerIn.text, taskDateIn.text)
                                    taskTitleIn.text = ""
                                    taskDateIn.text = ""
                                }
                            }
                        }
                    }
                }

                Rectangle {
                    width: parent.width
                    height: Math.max(30, Math.ceil(Theme.sp(24)))
                    radius: 6
                    color: Skin.kraft
                    border.color: Skin.rule
                    border.width: 1

                    Text {
                        anchors.left: parent.left
                        anchors.leftMargin: 8
                        anchors.verticalCenter: parent.verticalCenter
                        visible: dismissReasonIn.text.length === 0
                        text: Prepare.dismissReasonPlaceholder
                        color: Skin.muted
                        font.family: Skin.fontSans
                        font.pixelSize: Theme.sp(11)
                    }

                    TextInput {
                        id: dismissReasonIn
                        objectName: "dismissReasonInput"
                        anchors.fill: parent
                        anchors.leftMargin: 8
                        anchors.rightMargin: 8
                        verticalAlignment: TextInput.AlignVCenter
                        color: Skin.ink
                        font.family: Skin.fontSans
                        font.pixelSize: Theme.sp(12)
                        clip: true
                    }
                }

                Text {
                    objectName: "taskRefusalText"
                    width: parent.width
                    visible: Prepare.taskRefusalLine.length > 0
                    text: Prepare.taskRefusalLine
                    color: Skin.penRed
                    font.family: Skin.fontSans
                    font.pixelSize: Theme.sp(11)
                    wrapMode: Text.WordWrap
                }
            }
        }

        Text {
            objectName: "tasksEmptyText"
            width: parent.width
            visible: Prepare.taskItems.length === 0
            text: Prepare.tasksEmptyLine
            color: Skin.muted
            font.family: Skin.fontSans
            font.pixelSize: Theme.sp(13)
        }

        Repeater {
            model: Prepare.taskItems
            delegate: Rectangle {
                id: taskCard
                required property int index
                required property var modelData

                objectName: "taskCard" + index
                width: contentColumn.width
                height: taskInner.implicitHeight + 18
                radius: 8
                color: Skin.card
                border.color: Skin.rule
                border.width: 1

                Column {
                    id: taskInner
                    anchors.centerIn: parent
                    width: parent.width - 20
                    spacing: 6

                    Text {
                        width: parent.width
                        text: String(taskCard.modelData.title)
                        color: Skin.ink
                        font.family: Skin.fontSans
                        font.pixelSize: Theme.sp(14)
                        font.bold: true
                        wrapMode: Text.WordWrap
                    }

                    Text {
                        width: parent.width
                        text: String(taskCard.modelData.metaLine)
                        color: Skin.muted
                        font.family: Skin.fontSans
                        font.pixelSize: Theme.sp(12)
                        wrapMode: Text.WordWrap
                    }

                    Rectangle {
                        id: rowTrack
                        width: parent.width
                        height: 6
                        radius: 3
                        color: Skin.kraft
                        border.color: Skin.rule
                        border.width: 1

                        Rectangle {
                            anchors.left: parent.left
                            anchors.top: parent.top
                            anchors.bottom: parent.bottom
                            anchors.margins: 1
                            radius: 2
                            width: Number(taskCard.modelData.windowRatio) * Math.max(0, rowTrack.width - 2)
                            color: String(taskCard.modelData.urgency) === "overdue"
                                ? Skin.luggageOver
                                : (String(taskCard.modelData.urgency) === "urgent" ? Skin.luggageNear : Skin.luggageRoomy)
                        }
                    }

                    Row {
                        spacing: 8
                        visible: String(taskCard.modelData.status) === "open"
                              || String(taskCard.modelData.status) === "snoozed"

                        Rectangle {
                            objectName: "taskCompleteBtn" + taskCard.index
                            width: doneLbl.implicitWidth + 14
                            height: Math.max(30, Math.ceil(Theme.sp(24)))
                            radius: 6
                            color: Skin.actionButtonOn
                            border.color: Skin.rule
                            border.width: 1

                            Text {
                                id: doneLbl
                                anchors.centerIn: parent
                                text: Prepare.completeActionLabel
                                color: Skin.actionButtonOnText
                                font.family: Skin.fontSans
                                font.pixelSize: Theme.sp(11)
                            }

                            MouseArea {
                                anchors.fill: parent
                                onClicked: Prepare.completeInboxTask(String(taskCard.modelData.id))
                            }
                        }

                        Rectangle {
                            objectName: "taskSnoozeBtn" + taskCard.index
                            width: snoozeLbl.implicitWidth + 14
                            height: Math.max(30, Math.ceil(Theme.sp(24)))
                            radius: 6
                            color: Skin.kraft
                            border.color: Skin.rule
                            border.width: 1

                            Text {
                                id: snoozeLbl
                                anchors.centerIn: parent
                                text: Prepare.snoozeActionLabel
                                color: Skin.ink
                                font.family: Skin.fontSans
                                font.pixelSize: Theme.sp(11)
                            }

                            MouseArea {
                                anchors.fill: parent
                                onClicked: Prepare.snoozeInboxTask(String(taskCard.modelData.id))
                            }
                        }

                        Rectangle {
                            objectName: "taskDismissBtn" + taskCard.index
                            width: dismissLbl.implicitWidth + 14
                            height: Math.max(30, Math.ceil(Theme.sp(24)))
                            radius: 6
                            color: Skin.kraft
                            border.color: Skin.rule
                            border.width: 1

                            Text {
                                id: dismissLbl
                                anchors.centerIn: parent
                                text: Prepare.dismissActionLabel
                                color: Skin.penRed
                                font.family: Skin.fontSans
                                font.pixelSize: Theme.sp(11)
                            }

                            MouseArea {
                                anchors.fill: parent
                                onClicked: {
                                    if (Prepare.dismissInboxTask(String(taskCard.modelData.id), dismissReasonIn.text))
                                        dismissReasonIn.text = ""
                                }
                            }
                        }
                    }
                }
            }
        }

        // Document Vault section
        Text {
            width: parent.width
            text: Prepare.vaultHeaderLabel
            color: Skin.ink
            font.family: Skin.fontSans
            font.pixelSize: Theme.sp(16)
            font.bold: true
        }

        Rectangle {
            width: parent.width
            height: addDocCol.implicitHeight + 20
            radius: 8
            color: Skin.card
            border.color: Skin.rule
            border.width: 1

            Column {
                id: addDocCol
                anchors.centerIn: parent
                width: parent.width - 20
                spacing: 8

                Row {
                    spacing: 6
                    Repeater {
                        model: Prepare.docTypeChoices
                        delegate: Rectangle {
                            id: docKindChip
                            required property string modelData
                            width: docKindLbl.implicitWidth + 14
                            height: Math.max(28, Math.ceil(Theme.sp(22)))
                            radius: 12
                            color: panel.chosenDocType === docKindChip.modelData
                                ? Skin.tabChoiceOn : Skin.tabChoiceOff
                            border.color: Skin.rule
                            border.width: 1

                            Text {
                                id: docKindLbl
                                anchors.centerIn: parent
                                text: docKindChip.modelData
                                color: panel.chosenDocType === docKindChip.modelData
                                    ? Skin.tabChoiceOnText : Skin.tabChoiceOffText
                                font.family: Skin.fontSans
                                font.pixelSize: Theme.sp(11)
                            }

                            MouseArea {
                                anchors.fill: parent
                                onClicked: panel.chosenDocType = docKindChip.modelData
                            }
                        }
                    }
                }

                Item {
                    width: parent.width
                    height: Math.max(32, Math.ceil(Theme.sp(26)))

                    Rectangle {
                        anchors.left: parent.left
                        anchors.top: parent.top
                        anchors.bottom: parent.bottom
                        width: parent.width * 0.65
                        radius: 6
                        color: Skin.kraft
                        border.color: Skin.rule
                        border.width: 1

                        Text {
                            anchors.left: parent.left
                            anchors.leftMargin: 8
                            anchors.verticalCenter: parent.verticalCenter
                            visible: docTravelerIn.text.length === 0
                            text: Prepare.docTravelerPlaceholder
                            color: Skin.muted
                            font.family: Skin.fontSans
                            font.pixelSize: Theme.sp(12)
                        }

                        TextInput {
                            id: docTravelerIn
                            objectName: "docTravelerInput"
                            anchors.fill: parent
                            anchors.leftMargin: 8
                            anchors.rightMargin: 8
                            verticalAlignment: TextInput.AlignVCenter
                            color: Skin.ink
                            font.family: Skin.fontSans
                            font.pixelSize: Theme.sp(12)
                            clip: true
                        }
                    }

                    Rectangle {
                        anchors.right: parent.right
                        anchors.top: parent.top
                        anchors.bottom: parent.bottom
                        width: parent.width * 0.32
                        radius: 6
                        color: Skin.kraft
                        border.color: Skin.rule
                        border.width: 1

                        Text {
                            anchors.left: parent.left
                            anchors.leftMargin: 8
                            anchors.verticalCenter: parent.verticalCenter
                            visible: docNatIn.text.length === 0
                            text: Prepare.docNatPlaceholder
                            color: Skin.muted
                            font.family: Skin.fontSans
                            font.pixelSize: Theme.sp(12)
                        }

                        TextInput {
                            id: docNatIn
                            objectName: "docNatInput"
                            anchors.fill: parent
                            anchors.leftMargin: 8
                            anchors.rightMargin: 8
                            verticalAlignment: TextInput.AlignVCenter
                            color: Skin.ink
                            font.family: Skin.fontSans
                            font.pixelSize: Theme.sp(12)
                            clip: true
                        }
                    }
                }

                Item {
                    width: parent.width
                    height: Math.max(32, Math.ceil(Theme.sp(26)))

                    Rectangle {
                        anchors.left: parent.left
                        anchors.top: parent.top
                        anchors.bottom: parent.bottom
                        width: (parent.width - 6) / 2
                        radius: 6
                        color: Skin.kraft
                        border.color: Skin.rule
                        border.width: 1

                        Text {
                            anchors.left: parent.left
                            anchors.leftMargin: 8
                            anchors.verticalCenter: parent.verticalCenter
                            visible: docNumberIn.text.length === 0
                            text: Prepare.docNumberPlaceholder
                            color: Skin.muted
                            font.family: Skin.fontSans
                            font.pixelSize: Theme.sp(11)
                        }

                        TextInput {
                            id: docNumberIn
                            objectName: "docNumberInput"
                            anchors.fill: parent
                            anchors.leftMargin: 8
                            anchors.rightMargin: 8
                            verticalAlignment: TextInput.AlignVCenter
                            color: Skin.ink
                            font.family: Skin.fontSans
                            font.pixelSize: Theme.sp(12)
                            clip: true
                        }
                    }

                    Rectangle {
                        anchors.right: parent.right
                        anchors.top: parent.top
                        anchors.bottom: parent.bottom
                        width: (parent.width - 6) / 2
                        radius: 6
                        color: Skin.kraft
                        border.color: Skin.rule
                        border.width: 1

                        Text {
                            anchors.left: parent.left
                            anchors.leftMargin: 8
                            anchors.verticalCenter: parent.verticalCenter
                            visible: docExpiryIn.text.length === 0
                            text: Prepare.docExpiryPlaceholder
                            color: Skin.muted
                            font.family: Skin.fontSans
                            font.pixelSize: Theme.sp(11)
                        }

                        TextInput {
                            id: docExpiryIn
                            objectName: "docExpiryInput"
                            anchors.fill: parent
                            anchors.leftMargin: 8
                            anchors.rightMargin: 8
                            verticalAlignment: TextInput.AlignVCenter
                            color: Skin.ink
                            font.family: Skin.fontSans
                            font.pixelSize: Theme.sp(12)
                            clip: true
                        }
                    }
                }

                Rectangle {
                    objectName: "addDocBtn"
                    width: parent.width
                    height: Math.max(34, Math.ceil(Theme.sp(28)))
                    radius: 6
                    color: Skin.actionButtonOn
                    border.color: Skin.rule
                    border.width: 1

                    Text {
                        anchors.centerIn: parent
                        text: Prepare.addDocLabel
                        color: Skin.actionButtonOnText
                        font.family: Skin.fontSans
                        font.pixelSize: Theme.sp(12)
                        font.bold: true
                    }

                    MouseArea {
                        anchors.fill: parent
                        onClicked: {
                            if (docTravelerIn.text.trim().length > 0) {
                                Prepare.addVaultDocument(docTravelerIn.text,
                                                         panel.chosenDocType,
                                                         docNatIn.text,
                                                         docNumberIn.text,
                                                         docExpiryIn.text)
                                docNumberIn.text = ""
                                docExpiryIn.text = ""
                            }
                        }
                    }
                }
            }
        }

        Text {
            objectName: "vaultEmptyText"
            width: parent.width
            visible: Prepare.vaultDocuments.length === 0
            text: Prepare.vaultEmptyLine
            color: Skin.muted
            font.family: Skin.fontSans
            font.pixelSize: Theme.sp(13)
        }

        Repeater {
            model: Prepare.vaultDocuments
            delegate: Rectangle {
                id: docCard
                required property int index
                required property var modelData

                objectName: "vaultDocCard" + index
                width: contentColumn.width
                height: docInner.implicitHeight + 16
                radius: 8
                color: Skin.card
                border.color: Skin.rule
                border.width: 1

                Column {
                    id: docInner
                    anchors.left: parent.left
                    anchors.leftMargin: 10
                    anchors.right: docRemBtn.left
                    anchors.rightMargin: 8
                    anchors.verticalCenter: parent.verticalCenter
                    spacing: 4

                    Text {
                        width: parent.width
                        text: String(docCard.modelData.titleLine)
                        color: Skin.ink
                        font.family: Skin.fontSans
                        font.pixelSize: Theme.sp(13)
                        font.bold: true
                        wrapMode: Text.WordWrap
                    }

                    Text {
                        width: parent.width
                        text: String(docCard.modelData.subLine)
                        color: Skin.muted
                        font.family: Skin.fontSans
                        font.pixelSize: Theme.sp(11)
                        wrapMode: Text.WordWrap
                    }
                }

                Rectangle {
                    id: docRemBtn
                    anchors.right: parent.right
                    anchors.rightMargin: 10
                    anchors.verticalCenter: parent.verticalCenter
                    width: docRemLbl.implicitWidth + 12
                    height: Math.max(28, Math.ceil(Theme.sp(22)))
                    radius: 6
                    color: Skin.kraft
                    border.color: Skin.rule
                    border.width: 1

                    Text {
                        id: docRemLbl
                        anchors.centerIn: parent
                        text: Prepare.removeActionLabel
                        color: Skin.penRed
                        font.family: Skin.fontSans
                        font.pixelSize: Theme.sp(10)
                    }

                    MouseArea {
                        anchors.fill: parent
                        onClicked: Prepare.removeVaultDocument(String(docCard.modelData.id))
                    }
                }
            }
        }
    }
}
