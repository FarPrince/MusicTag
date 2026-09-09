import QtQuick
import QtQuick.Layouts
import QtQuick.Controls as QQC2
import QtQuick.Dialogs as Dialogs
import org.kde.kirigami as Kirigami
import org.kde.musictag

Kirigami.ScrollablePage {
    id: page
    title: i18nc("@title", "Configure MusicTag")

    Component.onDestruction: Config.save()

    ColumnLayout {
        spacing: Kirigami.Units.largeSpacing

        Kirigami.Heading { level: 3; text: i18n("File manager") }
        QQC2.CheckBox {
            text: i18n("Show \"Edit Tags with MusicTag\" in Dolphin's context menu")
            checked: Config.fileManagerIntegration
            onToggled: Config.fileManagerIntegration = checked
        }

        Kirigami.Separator { Layout.fillWidth: true }

        Kirigami.Heading { level: 3; text: i18n("Normalize Separators affects") }
        GridLayout {
            columns: 2
            Repeater {
                model: [
                    { key: "Title", label: i18n("Title") },
                    { key: "Album", label: i18n("Album") },
                    { key: "Artist", label: i18n("Artist") },
                    { key: "AlbumArtist", label: i18n("Album Artist") },
                    { key: "Comment", label: i18n("Comment") },
                    { key: "Composer", label: i18n("Composer") },
                    { key: "Genre", label: i18n("Genre") },
                ]
                delegate: QQC2.CheckBox {
                    required property var modelData
                    text: modelData.label
                    checked: Config.normalizeSeparatorFields.indexOf(modelData.key) !== -1
                    onToggled: {
                        let list = Config.normalizeSeparatorFields.slice();
                        const i = list.indexOf(modelData.key);
                        if (checked && i === -1) list.push(modelData.key);
                        else if (!checked && i !== -1) list.splice(i, 1);
                        Config.normalizeSeparatorFields = list;
                    }
                }
            }
        }

        Kirigami.Separator { Layout.fillWidth: true }

        Kirigami.Heading { level: 3; text: i18n("Lyrics search folders") }
        QQC2.Label {
            Layout.fillWidth: true
            wrapMode: Text.WordWrap
            font: Kirigami.Theme.smallFont
            color: Kirigami.Theme.disabledTextColor
            text: i18n("\"Search Lyrics\" scans these folders recursively for audio files with no .lrc yet.")
        }
        Repeater {
            model: Config.lyricsSearchDirectories
            delegate: RowLayout {
                required property string modelData
                required property int index
                Layout.fillWidth: true
                QQC2.Label { text: modelData; elide: Text.ElideMiddle; Layout.fillWidth: true }
                QQC2.ToolButton {
                    icon.name: "list-remove-symbolic"
                    onClicked: {
                        let list = Config.lyricsSearchDirectories.slice();
                        list.splice(index, 1);
                        Config.lyricsSearchDirectories = list;
                    }
                }
            }
        }
        QQC2.Button {
            text: i18n("Add Folder…")
            icon.name: "list-add-symbolic"
            onClicked: lyricsDirDialog.open()
        }
        Dialogs.FolderDialog {
            id: lyricsDirDialog
            onAccepted: {
                let list = Config.lyricsSearchDirectories.slice();
                const p = selectedFolder.toString().replace(/^file:\/\//, "");
                if (list.indexOf(p) === -1) list.push(p);
                Config.lyricsSearchDirectories = list;
            }
        }
    }
}
