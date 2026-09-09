import QtQuick
import QtQuick.Layouts
import QtQuick.Controls as QQC2
import org.kde.kirigami as Kirigami
import org.kde.musictag

Kirigami.ScrollablePage {
    id: page

    readonly property var lyrics: App.lyrics

    title: i18nc("@title", "Search Lyrics")

    Connections {
        target: App.lyrics
        function onNoDirectoriesConfigured() { noDirsDialog.open() }
    }

    Kirigami.PromptDialog {
        id: noDirsDialog
        title: i18nc("@title:window", "Search Lyrics")
        subtitle: i18n("Add at least one folder to search under Configure → Lyrics.")
        standardButtons: Kirigami.Dialog.Ok
    }

    actions: [
        Kirigami.Action {
            text: page.lyrics.running ? i18n("Cancel") : i18n("Start")
            icon.name: page.lyrics.running ? "dialog-cancel-symbolic" : "media-playback-start-symbolic"
            onTriggered: {
                if (page.lyrics.running)
                    page.lyrics.cancel()
                else
                    page.lyrics.search(Config.lyricsSearchDirectories)
            }
        }
    ]

    ColumnLayout {
        spacing: Kirigami.Units.largeSpacing

        QQC2.Label {
            Layout.fillWidth: true
            wrapMode: Text.WordWrap
            text: page.lyrics.status
        }

        QQC2.ProgressBar {
            Layout.fillWidth: true
            visible: page.lyrics.running || page.lyrics.total > 0
            indeterminate: page.lyrics.running && page.lyrics.total === 0
            from: 0
            to: Math.max(1, page.lyrics.total)
            value: page.lyrics.current
        }

        QQC2.Label {
            Layout.fillWidth: true
            visible: page.lyrics.summary.length > 0
            wrapMode: Text.WordWrap
            text: page.lyrics.summary
        }

        Repeater {
            model: page.lyrics.results
            delegate: RowLayout {
                required property var modelData
                Layout.fillWidth: true
                QQC2.Label {
                    text: modelData.fileName
                    elide: Text.ElideMiddle
                    Layout.fillWidth: true
                }
                QQC2.Label {
                    text: modelData.outcome
                    color: Kirigami.Theme.disabledTextColor
                }
            }
        }
    }
}
