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

    // Commit-and-move-down target for Enter in a cell editor. Lives on the root (its context
    // outlives the edit delegate) because the delegate's Component.onDestruction fires this
    // deferred, after its own context — and any `table` / `selection` id in it — is gone.
    function editBelow(row, column) {
        if (row < 0 || row >= table.rows)
            return;
        const idx = table.index(row, column);
        selection.setCurrentIndex(idx, ItemSelectionModel.ClearAndSelect | ItemSelectionModel.Rows);
        table.edit(idx);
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
            const idx = selection.selectedIndexes;
            // TableView's own cell-to-cell navigation while a cell is being edited (e.g.
            // Tab to the next column) clears the selection out from under us without
            // touching currentRow — nothing else here observes that, so the sidebar would
            // otherwise go blank for something that isn't a real deselect. Restore it.
            if (idx.length === 0 && table.currentRow >= 0) {
                const cur = table.index(table.currentRow, table.currentColumn);
                if (cur.valid) {
                    selection.setCurrentIndex(cur, ItemSelectionModel.ClearAndSelect | ItemSelectionModel.Rows);
                    return;
                }
            }
            let rows = {};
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
            onTriggered: {
                gridRoot.saveWidths(); // capture widths against the current order first
                App.columns.moveColumn(columnMenu.targetColumn, columnMenu.targetColumn - 1);
            }
        }
        QQC2.MenuItem {
            text: i18nc("@action:inmenu", "Move Right")
            enabled: columnMenu.targetColumn >= 1 && columnMenu.targetColumn < table.columns - 1
            onTriggered: {
                gridRoot.saveWidths();
                App.columns.moveColumn(columnMenu.targetColumn, columnMenu.targetColumn + 1);
            }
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
                onToggled: {
                    gridRoot.saveWidths();
                    App.columns.setVisible(modelData.key, checked);
                }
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
            // No movableColumns: TableView's section-reorder bookkeeping asserts out of
            // bounds when the proxy also reorders columns. Reordering goes through the
            // context menu (Move Left / Move Right) and the ColumnOrder setting instead.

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
                    acceptedButtons: Qt.LeftButton | Qt.RightButton
                    onTapped: (eventPoint, button) => {
                        if (button === Qt.RightButton) {
                            columnMenu.targetColumn = headerCell.index;
                            // Defer: opening a Menu synchronously from inside a pointer
                            // handler leaves the grab wedged (can't click anything else).
                            Qt.callLater(() => columnMenu.popup());
                        } else {
                            App.columns.toggleSort(headerCell.index);
                        }
                    }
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

                // TableView only moves its own internal "current" index on click — it never
                // touches selectionModel itself (that's only driven by keyboard navigation or
                // a SelectionRectangle drag), so a plain click would never populate the
                // sidebar. Mirror editBelow()'s call to select explicitly whenever the click
                // (or arrow keys) moves current to a new row. A TapHandler/MouseArea on the
                // delegate would do this too, but competes with editTriggers' own press
                // handling for the same click and breaks double-tap-to-edit.
                //
                // currentRow briefly goes to -1 when focus leaves the view (e.g. Tab out of
                // a cell editor); setCurrentIndex with the resulting invalid QModelIndex would
                // clear the selection entirely, wiping the sidebar. Only act on a real row.
                onCurrentRowChanged: {
                    if (table.currentRow < 0)
                        return;
                    const idx = table.index(table.currentRow, table.currentColumn);
                    if (idx.valid)
                        selection.setCurrentIndex(idx, ItemSelectionModel.ClearAndSelect | ItemSelectionModel.Rows);
                }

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

                Connections {
                    target: App.columns
                    // Order or visibility changed: explicit widths are keyed to the old visual
                    // indices, so drop them and let the provider re-supply from savedWidths
                    // (which the menu handlers refreshed before the change).
                    function onColumnsChanged() {
                        widthSaveTimer.stop();
                        table.clearColumnWidths();
                        table.forceLayout();
                    }
                }

                delegate: Rectangle {
                    id: cell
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
                        text: cell.model.display ?? ""
                        font.italic: cell.model.fieldDirty === true
                        color: cell.selected ? Kirigami.Theme.highlightedTextColor
                                             : Kirigami.Theme.textColor
                    }

                    TableView.editDelegate: QQC2.TextField {
                        id: editor
                        // The edit delegate is its own delegate instance: it gets the model
                        // roles and row/column injected as required properties (the cell
                        // delegate's `id` is not in scope here).
                        required property var model
                        required property int row
                        required property int column

                        property bool primed: false

                        anchors.fill: parent
                        text: editor.model.edit ?? ""
                        horizontalAlignment: Text.AlignLeft

                        // Bracket the edit: the model is written on every keystroke, but the
                        // row sort is held until the editor closes (see ColumnController).
                        property bool advanceOnClose: false

                        Component.onCompleted: {
                            App.columns.beginCellEdit();
                            selectAll();
                            forceActiveFocus();
                            editor.primed = true;
                        }
                        Component.onDestruction: {
                            App.columns.endCellEdit();
                            if (editor.advanceOnClose) {
                                // Bind the target now; this callback runs after this
                                // delegate's context (and its `gridRoot` id) is torn down.
                                const grid = gridRoot;
                                const c = editor.column;
                                const nextRow = editor.row + 1;
                                Qt.callLater(() => grid.editBelow(nextRow, c));
                            }
                        }

                        onTextEdited: {
                            if (editor.primed && editor.model.editable === true)
                                editor.model.edit = editor.text;
                        }
                        // Writes the value and, if this commit was driven by Return/Enter
                        // (TableView's filter swallows the key before QML sees it, so App
                        // reports it), arms the "move to the cell below" on close.
                        TableView.onCommit: {
                            if (editor.model.editable === true)
                                editor.model.edit = editor.text;
                            if (App.consumeEnterPressed())
                                editor.advanceOnClose = true;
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
