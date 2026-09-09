import QtQuick
import QtQuick.Layouts
import QtQuick.Controls as QQC2
import org.kde.kirigami as Kirigami
import org.kde.musictag

Item {
    id: gridRoot

    // KRearrangeColumnsProxyModel over a sort proxy over FileTableModel: rows are sorted and
    // columns are the visible subset (in the chosen order) picked in the header menu.
    readonly property var gridModel: App.columns.model

    // FileTableModel column index -> user-set pixel width. Kept keyed by *source* column so a
    // width survives hiding, showing and reordering. Mirrored into Config.columnState as JSON.
    property var savedWidths: ({})

    Component.onCompleted: {
        try {
            gridRoot.savedWidths = JSON.parse(App.columns.columnWidthsJson() || "{}");
        } catch (e) {
            gridRoot.savedWidths = {};
        }
    }

    function saveWidths() {
        let map = {};
        for (const k in gridRoot.savedWidths)
            map[k] = gridRoot.savedWidths[k];
        for (let i = 0; i < table.columns; ++i) {
            const w = table.explicitColumnWidth(i);
            if (w >= 0) {
                const src = App.columns.sourceColumnAt(i);
                if (src >= 0)
                    map[src] = Math.round(w);
            }
        }
        gridRoot.savedWidths = map;
        const json = JSON.stringify(map);
        if (json !== "{}")
            App.columns.setColumnWidthsJson(json);
    }

    Timer {
        id: widthSaveTimer
        interval: 600
        onTriggered: gridRoot.saveWidths()
    }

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
        // Visible column index the menu was opened on (-1 = opened past the last heading).
        property int targetColumn: -1

        QQC2.MenuItem {
            text: i18nc("@action:inmenu", "Move Left")
            enabled: columnMenu.targetColumn > 1
            onTriggered: App.columns.moveColumn(columnMenu.targetColumn, columnMenu.targetColumn - 1)
        }
        QQC2.MenuItem {
            text: i18nc("@action:inmenu", "Move Right")
            enabled: columnMenu.targetColumn >= 1 && columnMenu.targetColumn < table.columns - 1
            onTriggered: App.columns.moveColumn(columnMenu.targetColumn, columnMenu.targetColumn + 1)
        }
        QQC2.MenuSeparator {}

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

            delegate: Rectangle {
                id: headerCell
                required property int index
                required property string display

                Kirigami.Theme.colorSet: Kirigami.Theme.Header
                Kirigami.Theme.inherit: false

                implicitWidth: Kirigami.Units.gridUnit * 9
                implicitHeight: Math.round(Kirigami.Units.gridUnit * 1.8)
                color: Kirigami.Theme.backgroundColor

                RowLayout {
                    anchors.fill: parent
                    anchors.leftMargin: Kirigami.Units.smallSpacing
                    anchors.rightMargin: Kirigami.Units.smallSpacing
                    spacing: Kirigami.Units.smallSpacing

                    QQC2.Label {
                        Layout.fillWidth: true
                        text: headerCell.display
                        elide: Text.ElideRight
                        font.weight: App.columns.sortColumn === headerCell.index ? Font.Bold : Font.Normal
                    }
                    Kirigami.Icon {
                        visible: App.columns.sortColumn === headerCell.index
                        source: App.columns.sortOrder === 1 ? "view-sort-descending-symbolic"
                                                            : "view-sort-ascending-symbolic"
                        implicitWidth: Kirigami.Units.iconSizes.small
                        implicitHeight: Kirigami.Units.iconSizes.small
                    }
                }

                Kirigami.Separator {
                    anchors { right: parent.right; top: parent.top; bottom: parent.bottom }
                }

                TapHandler {
                    acceptedButtons: Qt.LeftButton
                    onTapped: App.columns.toggleSort(headerCell.index)
                }
                TapHandler {
                    acceptedButtons: Qt.RightButton
                    onTapped: {
                        columnMenu.targetColumn = headerCell.index;
                        columnMenu.popup();
                    }
                }
            }

            // Right-click in the empty area past the last heading: menu without a target.
            TapHandler {
                acceptedButtons: Qt.RightButton
                onTapped: {
                    columnMenu.targetColumn = -1;
                    columnMenu.popup();
                }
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

                property bool _reordering: false

                columnWidthProvider: function (column) {
                    const explicit = explicitColumnWidth(column);
                    if (explicit >= 0)
                        return explicit;
                    const src = App.columns.sourceColumnAt(column);
                    const saved = gridRoot.savedWidths[src];
                    if (saved !== undefined && saved > 0)
                        return saved;
                    return column === 0 ? Kirigami.Units.gridUnit * 16 : Kirigami.Units.gridUnit * 9;
                }

                onLayoutChanged: widthSaveTimer.restart()

                onColumnMoved: (logicalIndex, oldVisualIndex, newVisualIndex) => {
                    if (table._reordering)
                        return;
                    table._reordering = true;
                    gridRoot.saveWidths(); // capture widths before the rebuild drops explicit ones
                    App.columns.moveColumn(oldVisualIndex, newVisualIndex);
                    table.clearColumnReordering(); // proxy owns the order now; reset the view's map
                    Qt.callLater(() => table._reordering = false);
                }

                Connections {
                    target: App.columns
                    // Order or visibility changed: explicit widths are keyed to the old visual
                    // indices, so drop them and let the provider re-supply from savedWidths.
                    function onColumnsChanged() {
                        widthSaveTimer.stop();
                        table.clearColumnWidths();
                        table.forceLayout();
                    }
                }

                delegate: Rectangle {
                    required property bool selected
                    required property bool current
                    required property var model
                    required property int row
                    required property int column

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
                            const c = column;
                            const nextRow = row + 1;
                            if (model.editable === true)
                                model.edit = text;
                            TableView.commit();
                            // Enter moves the editor to the cell directly below (same column,
                            // which has the same editability).
                            if (nextRow < table.rows)
                                Qt.callLater(() => table.edit(table.index(nextRow, c)));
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
