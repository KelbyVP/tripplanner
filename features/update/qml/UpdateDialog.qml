pragma ComponentBehavior: Bound
import QtQuick
import QtQuick.Controls
import QtQuick.Layouts
import TripPlanner.Skin
import TripPlanner.Update

Popup {
    id: dialog
    modal: true
    focus: true
    closePolicy: Update.isDownloading ? Popup.NoAutoClose : (Popup.CloseOnEscape | Popup.CloseOnPressOutside)
    anchors.centerIn: Overlay.overlay
    width: Math.min(Overlay.overlay ? Overlay.overlay.width - 32 : 360, 360)
    padding: 20
    visible: true
    Component.onCompleted: open()
    onClosed: {
        if (Update.hasUpdate)
            Update.dismiss()
    }

    background: Rectangle {
        color: Skin.card
        radius: 12
        border.color: Skin.rule
        border.width: 1
    }

    Connections {
        target: Update
        function onUpdateStateChanged() {
            if (Update.hasUpdate)
                dialog.open()
            else
                dialog.close()
        }
    }

    Overlay.modal: Rectangle {
        color: Skin.scrim
    }

    contentItem: ColumnLayout {
        spacing: 12

        Text {
            text: "Update Available"
            color: Skin.navy
            font.family: Skin.fontSerif
            font.pixelSize: Theme.sp(20)
            font.weight: Font.Bold
        }

        Text {
            text: "Version " + Update.latestVersion + " is ready to install."
            color: Skin.ink
            font.family: Skin.fontSans
            font.pixelSize: Theme.sp(14)
            wrapMode: Text.WordWrap
            Layout.fillWidth: true
        }

        Rectangle {
            visible: Update.notes.length > 0
            Layout.fillWidth: true
            implicitHeight: notesText.implicitHeight + 16
            color: Skin.kraft
            radius: 6

            Text {
                id: notesText
                anchors.fill: parent
                anchors.margins: 8
                text: Update.notes
                color: Skin.muted
                font.family: Skin.fontSans
                font.pixelSize: Theme.sp(13)
                wrapMode: Text.WordWrap
            }
        }

        ColumnLayout {
            visible: Update.isDownloading
            Layout.fillWidth: true
            spacing: 4

            ProgressBar {
                Layout.fillWidth: true
                value: Update.downloadProgress
            }

            Text {
                text: Math.round(Update.downloadProgress * 100) + "% downloaded..."
                color: Skin.muted
                font.family: Skin.fontSans
                font.pixelSize: Theme.sp(12)
                Layout.alignment: Qt.AlignHCenter
            }
        }

        Text {
            visible: Update.statusMessage.length > 0
            text: Update.statusMessage
            color: Skin.penRed
            font.family: Skin.fontSans
            font.pixelSize: Theme.sp(12)
            wrapMode: Text.WordWrap
            Layout.fillWidth: true
        }

        RowLayout {
            Layout.fillWidth: true
            spacing: 12
            Layout.topMargin: 8

            Rectangle {
                Layout.fillWidth: true
                height: 40
                radius: 6
                color: Skin.kraft
                border.color: Skin.rule
                border.width: 1

                Text {
                    anchors.centerIn: parent
                    text: Update.isDownloading ? "Cancel" : "Later"
                    color: Skin.ink
                    font.family: Skin.fontSans
                    font.pixelSize: Theme.sp(14)
                }

                MouseArea {
                    anchors.fill: parent
                    onClicked: {
                        if (Update.isDownloading) {
                            Update.cancelDownload()
                        } else {
                            Update.dismiss()
                            dialog.close()
                        }
                    }
                }
            }

            Rectangle {
                Layout.fillWidth: true
                height: 40
                radius: 6
                color: Skin.navy

                Text {
                    anchors.centerIn: parent
                    text: Update.isDownloading ? "Downloading..." : "Update Now"
                    color: Skin.frame
                    font.family: Skin.fontSans
                    font.pixelSize: Theme.sp(14)
                    font.weight: Font.DemiBold
                }

                opacity: (!Update.isDownloading && Update.canDownload) ? 1.0 : 0.5

                MouseArea {
                    anchors.fill: parent
                    enabled: !Update.isDownloading && Update.canDownload
                    onClicked: Update.downloadAndInstall()
                }
            }
        }
    }
}
