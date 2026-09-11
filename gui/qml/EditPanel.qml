import QtQuick
import QtQuick.Layouts
import QtQuick.Controls as QQC2
import org.kde.kirigami as Kirigami
import org.kde.musictag

ColumnLayout {
    id: panel
    spacing: Kirigami.Units.smallSpacing

    readonly property var ep: App.editPanel

    component TagField: RowLayout {
        id: field
        property string label
        property string fieldName
        property string value
        property bool mixed
        Layout.fillWidth: true

        QQC2.Label {
            text: field.label
            Layout.preferredWidth: Kirigami.Units.gridUnit * 6
            horizontalAlignment: Text.AlignRight
            color: Kirigami.Theme.disabledTextColor
        }
        QQC2.TextField {
            id: textField
            Layout.fillWidth: true
            text: field.value
            placeholderText: field.mixed ? i18nc("mixed values in a multi-file selection", "<keep>") : ""
            onEditingFinished: {
                if (activeFocus || text !== field.value)
                    panel.ep.commit(field.fieldName, text)
            }
            Connections {
                target: field
                // `text: field.value` is a one-way binding that the user's own keystrokes
                // permanently sever (any external write to a bound property removes the
                // binding); resync explicitly so switching the selection after an edit
                // doesn't leave this field showing the previous file's text.
                function onValueChanged() { textField.text = field.value }
            }
        }
    }

    Kirigami.Heading {
        level: 3
        text: panel.ep.multiSelection
            ? i18np("Editing %1 file", "Editing %1 files", panel.ep.count)
            : i18n("Tags")
        Layout.fillWidth: true
    }

    TagField { label: i18n("Title");        fieldName: "Title";       value: panel.ep.title;       mixed: panel.ep.titleMixed }
    TagField { label: i18n("Artist");       fieldName: "Artist";      value: panel.ep.artist;      mixed: panel.ep.artistMixed }
    TagField { label: i18n("Album");        fieldName: "Album";       value: panel.ep.album;       mixed: panel.ep.albumMixed }
    TagField { label: i18n("Album Artist"); fieldName: "AlbumArtist"; value: panel.ep.albumArtist; mixed: panel.ep.albumArtistMixed }
    TagField { label: i18n("Genre");        fieldName: "Genre";       value: panel.ep.genre;       mixed: panel.ep.genreMixed }
    TagField { label: i18n("Composer");     fieldName: "Composer";    value: panel.ep.composer;    mixed: panel.ep.composerMixed }
    TagField { label: i18n("Comment");      fieldName: "Comment";     value: panel.ep.comment;     mixed: panel.ep.commentMixed }
    TagField { label: i18n("Year");         fieldName: "Year";        value: panel.ep.year;        mixed: panel.ep.yearMixed }
    TagField { label: i18n("Track");        fieldName: "TrackNumber"; value: panel.ep.trackNumber; mixed: panel.ep.trackNumberMixed }
    TagField { label: i18n("Disc");         fieldName: "DiscNumber";  value: panel.ep.discNumber;  mixed: panel.ep.discNumberMixed }

    QQC2.Label {
        visible: panel.ep.multiSelection
        Layout.fillWidth: true
        wrapMode: Text.WordWrap
        font: Kirigami.Theme.smallFont
        color: Kirigami.Theme.disabledTextColor
        text: i18n("Rename files one at a time from the file list (F2).")
    }

    Kirigami.Separator { Layout.fillWidth: true; visible: panel.ep.techInfoVisible }

    QQC2.Label {
        visible: panel.ep.techInfoVisible
        Layout.fillWidth: true
        wrapMode: Text.WordWrap
        font: Kirigami.Theme.smallFont
        textFormat: Text.PlainText
        text: panel.ep.techInfo
    }
}
