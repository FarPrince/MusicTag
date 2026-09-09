import QtQuick
import QtQuick.Layouts
import QtQuick.Controls as QQC2
import org.kde.kirigami as Kirigami
import org.kde.musictag

Item {
    id: gridRoot

    // KRearrangeColumnsProxyModel over FileTableModel: rows map 1:1 to source, columns are
    // the visible subset chosen in the header menu.
    readonly property var gridModel: App.columns.model

    ItemSelectionModel {
        id: selection
        model: gridRoot.gridModel
        onSelectionChanged: {
            let rows = {};
            const idx = selection.selectedIndexes;
            for (let i = 0; i < idx.length; ++i)
                rows[idx[i].row] = true;
            App.setSelection(Object.keys(rows).map(r => parseInt(r)));
        }
    }

    QQC2.Menu {
        id: columnMenu
        Repeater {
            model: App.columns.columns
            delegate: QQC2.MenuItem {
                required property var modelData
                text: modelData.label
                checkable: true
                checked: modelData.visible
                enabled: !modelData.alwaysOn
                onToggled: App.columns.setVisible(modelData.key, checked)
            }
        }
    }

    ColumnLayout {
        anchors.fill: parent
        spacing: 0

        QQC2.HorizontalHeaderView {
            id: header
            Layout.fillWidth: true
            syncView: table
            clip: true
            resizableColumns: true
            movableColumns: true

            TapHandler {
                acceptedButtons: Qt.RightButton
                onTapped: columnMenu.popup()
            }
        }

        QQC2.ScrollView {
            Layout.fillWidth: true
            Layout.fillHeight: true

            TableView {
                id: table
                model: gridRoot.gridModel
                clip: true
                interactive: true
                selectionModel: selection
                selectionBehavior: TableView.SelectRows
                selectionMode: TableView.ExtendedSelection
                editTriggers: TableView.DoubleTapped | TableView.EditKeyPressed

                columnWidthProvider: function (column) {
                    const w = explicitColumnWidth(column);
                    if (w >= 0)
                        return w;
                    return column === 0 ? Kirigami.Units.gridUnit * 16 : Kirigami.Units.gridUnit * 9;
                }

                delegate: Rectangle {
                    required property bool selected
                    required property bool current
                    required property var model
                    required property int row

                    implicitWidth: Kirigami.Units.gridUnit * 9
                    implicitHeight: Math.round(Kirigami.Units.gridUnit * 1.6)
                    color: selected ? Kirigami.Theme.highlightColor
                                    : (row % 2 ? Kirigami.Theme.alternateBackgroundColor
                                              : Kirigami.Theme.backgroundColor)

                    QQC2.Label {
                        anchors.fill: parent
                        anchors.leftMargin: Kirigami.Units.smallSpacing
                        anchors.rightMargin: Kirigami.Units.smallSpacing
                        verticalAlignment: Text.AlignVCenter
                        elide: Text.ElideRight
                        text: model.display ?? ""
                        font.italic: model.fieldDirty === true
                        color: parent.selected ? Kirigami.Theme.highlightedTextColor
                                               : Kirigami.Theme.textColor
                    }

                    TableView.editDelegate: QQC2.TextField {
                        anchors.fill: parent
                        visible: model.editable === true
                        text: model.edit ?? ""
                        horizontalAlignment: Text.AlignLeft
                        Component.onCompleted: { selectAll(); forceActiveFocus() }
                        onAccepted: {
                            if (model.editable === true)
                                model.edit = text;
                            TableView.commit();
                        }
                        Keys.onEscapePressed: TableView.view.closeEditor()
                    }
                }
            }
        }
    }

    Kirigami.PlaceholderMessage {
        anchors.centerIn: parent
        width: parent.width - Kirigami.Units.gridUnit * 4
        visible: App.fileModel.rowCount === 0
        icon.name: "folder-music-symbolic"
        text: i18n("No folder open")
        explanation: i18n("Open a folder to edit the tags of the audio files inside it.")
    }
}
