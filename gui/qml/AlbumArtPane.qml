import QtQuick
import QtQuick.Layouts
import QtQuick.Controls as QQC2
import QtQuick.Dialogs as Dialogs
import org.kde.kirigami as Kirigami
import org.kde.musictag

ColumnLayout {
    id: pane
    spacing: Kirigami.Units.smallSpacing

    readonly property var art: App.albumArt

    Kirigami.Heading { level: 3; text: i18n("Album Art"); Layout.fillWidth: true }

    Rectangle {
        Layout.fillWidth: true
        Layout.preferredHeight: width
        color: Kirigami.Theme.alternateBackgroundColor
        border.color: Qt.rgba(Kirigami.Theme.textColor.r, Kirigami.Theme.textColor.g,
                              Kirigami.Theme.textColor.b, 0.15)
        radius: Kirigami.Units.smallSpacing

        Image {
            anchors.fill: parent
            anchors.margins: Kirigami.Units.smallSpacing
            fillMode: Image.PreserveAspectFit
            asynchronous: true
            cache: false
            source: pane.art.imageDataUri
            visible: pane.art.hasImage && !pane.art.mixed
        }
        QQC2.Label {
            anchors.centerIn: parent
            visible: !pane.art.hasImage || pane.art.mixed
            color: Kirigami.Theme.disabledTextColor
            text: pane.art.mixed ? i18n("Multiple images")
                                 : (pane.art.enabled ? i18n("No album art") : i18n("Nothing selected"))
        }

        TapHandler {
            acceptedButtons: Qt.RightButton
            onTapped: artMenu.popup()
        }
    }

    QQC2.Label {
        Layout.fillWidth: true
        visible: pane.art.details.length > 0
        text: pane.art.details
        font: Kirigami.Theme.smallFont
        color: Kirigami.Theme.disabledTextColor
        elide: Text.ElideRight
    }

    RowLayout {
        Layout.fillWidth: true
        QQC2.Button {
            text: i18n("Replace…")
            icon.name: "insert-image-symbolic"
            enabled: pane.art.enabled
            onClicked: openImageDialog.open()
        }
        QQC2.Button {
            text: i18n("Remove")
            icon.name: "edit-delete-symbolic"
            enabled: pane.art.enabled
            onClicked: pane.art.removeArt()
        }
        Item { Layout.fillWidth: true }
        QQC2.ToolButton {
            icon.name: "overflow-menu-symbolic"
            onClicked: artMenu.popup()
        }
    }

    QQC2.Menu {
        id: artMenu
        QQC2.MenuItem { text: i18n("Replace…"); enabled: pane.art.enabled; onTriggered: openImageDialog.open() }
        QQC2.MenuItem { text: i18n("Paste"); enabled: pane.art.enabled; onTriggered: pane.art.pasteFromClipboard() }
        QQC2.MenuItem { text: i18n("Copy"); enabled: pane.art.hasImage && !pane.art.mixed; onTriggered: pane.art.copyToClipboard() }
        QQC2.MenuItem { text: i18n("Extract…"); enabled: pane.art.hasImage && !pane.art.mixed; onTriggered: saveImageDialog.open() }
        QQC2.MenuSeparator {}
        QQC2.MenuItem { text: i18n("Remove"); enabled: pane.art.enabled; onTriggered: pane.art.removeArt() }
    }

    Dialogs.FileDialog {
        id: openImageDialog
        title: i18nc("@title:window", "Choose Image")
        nameFilters: [i18n("Images (*.png *.jpg *.jpeg *.gif *.bmp *.webp)")]
        onAccepted: pane.art.replaceFromFile(selectedFile)
    }
    Dialogs.FileDialog {
        id: saveImageDialog
        title: i18nc("@title:window", "Extract Album Art")
        fileMode: Dialogs.FileDialog.SaveFile
        onAccepted: pane.art.extractToFile(selectedFile)
    }
}
