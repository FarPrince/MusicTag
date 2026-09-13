import QtQuick
import QtQuick.Layouts
import QtQuick.Controls as QQC2
import QtQuick.Dialogs as Dialogs
import org.kde.kirigami as Kirigami
import org.kde.musictag

Kirigami.ApplicationWindow {
    id: root

    // The platform (Plasma/Wayland) already appends the application's display name
    // ("MusicTag") to whatever is set here, so this holds only the "document" part —
    // otherwise the window title/task-switcher entry reads "MusicTag — path — MusicTag".
    title: App.currentFolder

    minimumWidth: Kirigami.Units.gridUnit * 40
    minimumHeight: Kirigami.Units.gridUnit * 28
    width: Config.windowWidth > 0 ? Config.windowWidth : Kirigami.Units.gridUnit * 62
    height: Config.windowHeight > 0 ? Config.windowHeight : Kirigami.Units.gridUnit * 40

    onClosing: (close) => {
        if (App.hasDirty()) {
            close.accepted = false
            quitDialog.open()
            return
        }
        Config.windowWidth = root.width
        Config.windowHeight = root.height
        Config.save()
    }

    Kirigami.PromptDialog {
        id: quitDialog
        title: i18nc("@title:window", "Discard changes?")
        subtitle: i18n("Some changes could not be saved. Quit and discard them?")
        standardButtons: Kirigami.Dialog.Discard | Kirigami.Dialog.Cancel
        onDiscarded: Qt.quit()
    }

    Kirigami.Action {
        id: openAction
        text: i18nc("@action", "Open Folder…")
        icon.name: "folder-open-symbolic"
        shortcut: StandardKey.Open
        onTriggered: folderDialog.open()
    }
    Kirigami.Action {
        id: saveAction
        text: i18nc("@action", "Save All")
        icon.name: "document-save-all-symbolic"
        shortcut: StandardKey.Save
        enabled: App.dirtyCount > 0
        onTriggered: App.saveAll()
    }
    Kirigami.Action {
        id: refreshAction
        text: i18nc("@action", "Reload Folder")
        icon.name: "view-refresh-symbolic"
        shortcut: StandardKey.Refresh
        enabled: App.currentFolder.length > 0
        onTriggered: {
            if (App.hasDirty())
                discardDialog.openThen(() => App.refresh())
            else
                App.refresh()
        }
    }
    Kirigami.Action {
        id: undoAction
        text: App.canUndo ? i18nc("@action", "Undo %1", App.undoText) : i18nc("@action", "Undo")
        icon.name: "edit-undo-symbolic"
        shortcut: StandardKey.Undo
        enabled: App.canUndo
        onTriggered: App.undo()
    }
    Kirigami.Action {
        id: redoAction
        text: App.canRedo ? i18nc("@action", "Redo %1", App.redoText) : i18nc("@action", "Redo")
        icon.name: "edit-redo-symbolic"
        shortcut: StandardKey.Redo
        enabled: App.canRedo
        onTriggered: App.redo()
    }
    Kirigami.Action {
        id: normalizeAction
        text: i18nc("@action", "Normalize Separators")
        icon.name: "text-flow-into-frame-symbolic"
        enabled: App.fileModel.rowCount > 0
        onTriggered: App.normalizeSeparators()
    }
    Kirigami.Action {
        id: lyricsAction
        text: i18nc("@action", "Search Lyrics…")
        icon.name: "download-symbolic"
        onTriggered: root.pageStack.layers.push(Qt.resolvedUrl("LyricsSearchPage.qml"))
    }
    Kirigami.Action {
        id: settingsAction
        text: i18nc("@action", "Configure…")
        icon.name: "configure-symbolic"
        shortcut: StandardKey.Preferences
        onTriggered: root.pageStack.layers.push(Qt.resolvedUrl("SettingsPage.qml"))
    }

    Dialogs.FolderDialog {
        id: folderDialog
        title: i18nc("@title:window", "Open Folder")
        onAccepted: {
            if (App.hasDirty())
                discardDialog.openThen(() => App.openFolder(selectedFolder))
            else
                App.openFolder(selectedFolder)
        }
    }

    Kirigami.PromptDialog {
        id: discardDialog
        title: i18nc("@title:window", "Discard changes?")
        subtitle: i18n("There are unsaved changes. Discard them and continue?")
        standardButtons: Kirigami.Dialog.Discard | Kirigami.Dialog.Cancel
        property var _cont: null
        function openThen(cont) { _cont = cont; open() }
        onDiscarded: { const c = _cont; _cont = null; close(); if (c) c() }
    }

    Kirigami.PromptDialog {
        id: errorDialog
        title: i18nc("@title:window", "MusicTag")
        standardButtons: Kirigami.Dialog.Ok
        function show(msg) { subtitle = msg; open() }
    }

    Connections {
        target: App
        function onRenameFailed(message) { errorDialog.show(message) }
        function onScanFailed(message) { errorDialog.show(message) }
        function onSaveFailed(summary) {
            errorDialog.title = i18nc("@title:window", "Some files could not be saved")
            errorDialog.show(summary)
        }
    }

    // A plain toolbar instead of Kirigami's per-page global toolbar: full control over
    // alignment (flush left, flush with the file grid below) with no page title to strip out.
    header: QQC2.ToolBar {
        leftPadding: 0
        RowLayout {
            anchors.fill: parent
            spacing: 0
            QQC2.ToolButton { action: openAction }
            QQC2.ToolButton { action: saveAction }
            QQC2.ToolButton { action: refreshAction }
            QQC2.ToolButton { action: undoAction }
            QQC2.ToolButton { action: redoAction }
            QQC2.ToolButton { action: normalizeAction }
            QQC2.ToolButton { action: lyricsAction }
            QQC2.ToolButton { action: settingsAction }
            Item { Layout.fillWidth: true }
        }
    }

    pageStack.initialPage: Kirigami.Page {
        padding: 0
        globalToolBarStyle: Kirigami.ApplicationHeaderStyle.None

        RowLayout {
            anchors.fill: parent
            spacing: 0

            FileGrid {
                id: grid
                Layout.fillWidth: true
                Layout.fillHeight: true
            }

            Kirigami.Separator { Layout.fillHeight: true }

            QQC2.ScrollView {
                id: sidebarScroll
                Layout.preferredWidth: Kirigami.Units.gridUnit * 22
                Layout.fillHeight: true
                contentWidth: availableWidth
                clip: true

                ColumnLayout {
                    width: sidebarScroll.availableWidth
                    spacing: Kirigami.Units.largeSpacing

                    AlbumArtPane { Layout.fillWidth: true; Layout.margins: Kirigami.Units.largeSpacing }
                    Kirigami.Separator { Layout.fillWidth: true }
                    EditPanel { Layout.fillWidth: true; Layout.margins: Kirigami.Units.largeSpacing }
                }
            }
        }
    }

    footer: QQC2.ToolBar {
        RowLayout {
            anchors.fill: parent
            QQC2.Label {
                text: App.statusMessage
                elide: Text.ElideRight
                Layout.fillWidth: true
            }
            QQC2.Label {
                visible: App.dirtyCount > 0
                text: i18np("%1 unsaved file", "%1 unsaved files", App.dirtyCount)
                color: Kirigami.Theme.neutralTextColor
            }
            QQC2.BusyIndicator {
                running: App.busy
                visible: App.busy
                implicitHeight: Kirigami.Units.gridUnit
                implicitWidth: Kirigami.Units.gridUnit
            }
        }
    }
}
