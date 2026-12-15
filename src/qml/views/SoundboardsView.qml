import QtQuick
import QtQuick.Controls
import QtQuick.Layouts
import QtQuick.Dialogs
import ".."

Item {
    id: root

    property real tileScale: typeof projectController !== "undefined" ? projectController.tileScale : 1.0
    property var currentGrid: (typeof projectController !== "undefined" && projectController.tabModel)
                              ? projectController.tabModel.currentGridModel : null
    property bool searchVisible: false
    property string searchText: ""
    readonly property bool isFiltering: searchVisible && searchText.trim().length > 0
    readonly property bool isCompactListView: typeof projectController !== "undefined" && projectController.compactListView
    property var pendingLocateTile: null
    property string recoveryToastText: ""

    signal configureTabPttRequested(int index)
    signal importDirectoryRequested()

    function formatRowTime(ms) {
        if (!ms || ms <= 0) return "00:00";
        var totalSec = Math.floor(ms / 1000);
        var min = Math.floor(totalSec / 60);
        var sec = totalSec % 60;
        return (min < 10 ? "0" + min : min) + ":" + (sec < 10 ? "0" + sec : sec);
    }

    function openLocateForTile(t) {
        if (!t) return;
        pendingLocateTile = t;
        locateTileFileDialog.open();
    }

    Timer {
        id: recoveryToastTimer
        interval: 3500
        onTriggered: root.recoveryToastText = ""
    }

    function openSearch() {
        searchVisible = true;
        searchField.forceActiveFocus();
        searchField.selectAll();
    }

    function closeSearch() {
        searchVisible = false;
        searchText = "";
        searchField.text = "";
    }

    function toggleSearch() {
        if (searchVisible && searchField.activeFocus) {
            closeSearch();
        } else {
            openSearch();
        }
    }

    function setSearchQuery(query) {
        searchVisible = true;
        searchField.text = query;
        searchText = query;
    }

    function tileMatchesQuery(tile, q) {
        if (!tile) return false;
        if (!q || q.length === 0) return true;
        if (tile.displayName && tile.displayName.toLowerCase().indexOf(q) !== -1) return true;
        if (tile.hotkey && tile.hotkey.toLowerCase().indexOf(q) !== -1) return true;
        if (tile.filePath && tile.filePath.length > 0) {
            var idx = tile.filePath.lastIndexOf('/');
            var base = idx >= 0 ? tile.filePath.substring(idx + 1) : tile.filePath;
            if (base.toLowerCase().indexOf(q) !== -1) return true;
        }
        return false;
    }

    readonly property var filteredIndices: {
        if (!root.currentGrid) return [];
        var n = root.currentGrid.count;
        var q = root.searchText.trim().toLowerCase();
        var out = [];
        for (var i = 0; i < n; ++i) {
            var t = root.currentGrid.tileAt(i);
            if (q.length === 0 || root.tileMatchesQuery(t, q)) {
                out.push(i);
            }
        }
        return out;
    }

    ColumnLayout {
        anchors.fill: parent
        spacing: 0

        // Dynamic Tab Bar
        SoundboardTabBar {
            id: tabBar
            Layout.fillWidth: true
            tabModel: typeof projectController !== "undefined" ? projectController.tabModel : null
            searchActive: root.searchVisible
            onToggleSearchRequested: root.toggleSearch()
            onAddTabRequested: {
                if (projectController && projectController.tabModel) {
                    projectController.tabModel.addTab();
                }
            }
            onImportDirectoryRequested: {
                root.importDirectoryRequested();
            }
            onCloneTabRequested: (index) => {
                if (projectController && projectController.tabModel) {
                    projectController.tabModel.cloneTab(index);
                }
            }
            onCloseTabRequested: (index) => {
                root.requestCloseTab(index);
            }
            onRenameTabRequested: (index) => {
                renameDialog.targetIndex = index;
                if (projectController && projectController.tabModel) {
                    renameField.text = projectController.tabModel.tabNameAt(index);
                }
                renameDialog.open();
            }
            onSetTabHotkeyRequested: (index) => {
                root.requestSetTabHotkey(index);
            }
            onConfigureTabPttRequested: (index) => {
                root.configureTabPttRequested(index);
            }
            onTileDroppedOnTab: (srcTab, srcTile, dstTab, copyMode) => {
                if (projectController && projectController.tabModel) {
                    projectController.tabModel.transferTileToTab(srcTab, srcTile, dstTab, copyMode);
                }
            }
        }

        // Instant Search & Filter Bar (Ctrl+F)
        Rectangle {
            id: searchBar
            visible: root.searchVisible
            Layout.fillWidth: true
            Layout.preferredHeight: visible ? 48 : 0
            color: "#1B1E22"
            border.color: "#2C3036"
            border.width: 1

            RowLayout {
                anchors.fill: parent
                anchors.leftMargin: 14
                anchors.rightMargin: 14
                spacing: 10

                Text {
                    text: "🔍"
                    color: searchField.activeFocus ? "#A855F7" : "#8E96A0"
                    font.pointSize: 11
                }

                TextField {
                    id: searchField
                    Layout.fillWidth: true
                    Layout.preferredHeight: 34
                    placeholderText: qsTr("Filter tiles by name, hotkey, or filename… (Esc to close)")
                    placeholderTextColor: "#7E8590"
                    color: "#FFFFFF"
                    font.pointSize: 10
                    selectByMouse: true
                    leftPadding: 10
                    rightPadding: 10
                    onTextChanged: root.searchText = text
                    Keys.onEscapePressed: root.closeSearch()

                    background: Rectangle {
                        radius: 6
                        color: searchField.activeFocus ? "#30353C" : (searchField.hovered ? "#2D3238" : "#282C32")
                        border.color: searchField.activeFocus ? "#8E2DE2" : "#383D45"
                        border.width: searchField.activeFocus ? 2 : 1
                    }
                }

                // Match Count Pill
                Rectangle {
                    visible: root.isFiltering && root.currentGrid
                    implicitWidth: matchCountText.implicitWidth + 16
                    implicitHeight: 26
                    radius: 13
                    color: root.filteredIndices.length > 0 ? "#241934" : "#341C20"
                    border.color: root.filteredIndices.length > 0 ? "#8E2DE2" : "#E74C3C"
                    border.width: 1

                    Text {
                        id: matchCountText
                        anchors.centerIn: parent
                        text: qsTr("%1 of %2").arg(root.filteredIndices.length).arg(root.currentGrid ? root.currentGrid.count : 0)
                        color: root.filteredIndices.length > 0 ? "#E0C3FC" : "#FCA5A5"
                        font.pointSize: 8.5
                        font.bold: true
                    }
                }

                // Clear Query Button
                Button {
                    visible: searchField.text.length > 0
                    Layout.preferredHeight: 28
                    Layout.preferredWidth: clearText.implicitWidth + 20
                    flat: true
                    onClicked: {
                        searchField.text = "";
                        searchField.forceActiveFocus();
                    }

                    background: Rectangle {
                        radius: 6
                        color: parent.hovered ? "#353A42" : "#262A30"
                        border.color: "#434954"
                        border.width: 1
                    }

                    contentItem: Text {
                        id: clearText
                        text: qsTr("Clear")
                        color: "#E0E0E0"
                        font.pointSize: 8.5
                        font.bold: true
                        horizontalAlignment: Text.AlignHCenter
                        verticalAlignment: Text.AlignVCenter
                    }
                }

                // Close Filter Bar Button
                Button {
                    Layout.preferredWidth: 28
                    Layout.preferredHeight: 28
                    flat: true
                    onClicked: root.closeSearch()

                    background: Rectangle {
                        radius: 6
                        color: parent.hovered ? "#E74C3C" : "#262A30"
                        border.color: parent.hovered ? "#E74C3C" : "#434954"
                        border.width: 1
                    }

                    contentItem: Text {
                        text: "×"
                        color: "#FFFFFF"
                        font.pointSize: 13
                        font.bold: true
                        horizontalAlignment: Text.AlignHCenter
                        verticalAlignment: Text.AlignVCenter
                    }

                    ToolTip.visible: hovered
                    ToolTip.text: qsTr("Close Search (Esc)")
                }
            }
        }

        // Missing Files Recovery Banner
        Rectangle {
            id: missingBanner
            visible: typeof projectController !== "undefined" && (projectController.missingFilesCount > 0 || root.recoveryToastText.length > 0)
            Layout.fillWidth: true
            Layout.preferredHeight: visible ? 40 : 0
            color: (typeof projectController !== "undefined" && projectController.missingFilesCount > 0) ? "#2B1E10" : "#0D2B22"
            border.color: (typeof projectController !== "undefined" && projectController.missingFilesCount > 0) ? "#D97706" : "#10B981"
            border.width: 1

            RowLayout {
                anchors.fill: parent
                anchors.leftMargin: 14
                anchors.rightMargin: 14
                spacing: 10

                Text {
                    text: (typeof projectController !== "undefined" && projectController.missingFilesCount > 0) ? "⚠" : "✓"
                    color: (typeof projectController !== "undefined" && projectController.missingFilesCount > 0) ? "#FCD34D" : "#6EE7B7"
                    font.pointSize: 11
                    font.bold: true
                }

                Text {
                    Layout.fillWidth: true
                    text: (typeof projectController !== "undefined" && projectController.missingFilesCount > 0)
                          ? qsTr("%1 missing audio file(s) detected across this project.").arg(projectController.missingFilesCount)
                          : root.recoveryToastText
                    color: (typeof projectController !== "undefined" && projectController.missingFilesCount > 0) ? "#FDE68A" : "#A7F3D0"
                    font.pointSize: 9.5
                    font.bold: true
                    elide: Text.ElideRight
                }

                Button {
                    visible: typeof projectController !== "undefined" && projectController.missingFilesCount > 0
                    Layout.preferredHeight: 26
                    Layout.preferredWidth: relocateBtnTxt.implicitWidth + 18
                    flat: true
                    onClicked: relocateFolderDialog.open()
                    background: Rectangle {
                        radius: 5
                        color: parent.hovered ? "#D97706" : "#92400E"
                        border.color: "#F59E0B"
                        border.width: 1
                    }
                    contentItem: Text {
                        id: relocateBtnTxt
                        text: qsTr("Relocate Folder…")
                        color: "#FFFFFF"
                        font.pointSize: 8.5
                        font.bold: true
                        horizontalAlignment: Text.AlignHCenter
                        verticalAlignment: Text.AlignVCenter
                    }
                }

                Button {
                    visible: typeof projectController !== "undefined" && projectController.missingFilesCount > 0
                    Layout.preferredHeight: 26
                    Layout.preferredWidth: recheckBtnTxt.implicitWidth + 16
                    flat: true
                    onClicked: {
                        if (typeof projectController !== "undefined") projectController.refreshMissingFiles();
                    }
                    background: Rectangle {
                        radius: 5
                        color: parent.hovered ? "#3A3F47" : "#262A30"
                        border.color: "#525866"
                        border.width: 1
                    }
                    contentItem: Text {
                        id: recheckBtnTxt
                        text: qsTr("Re-check")
                        color: "#E5E7EB"
                        font.pointSize: 8.5
                        font.bold: true
                        horizontalAlignment: Text.AlignHCenter
                        verticalAlignment: Text.AlignVCenter
                    }
                }
            }
        }

        // Soundboard Grid Area
        Rectangle {
            id: gridArea
            Layout.fillWidth: true
            Layout.fillHeight: true
            color: "#181A1B"
            clip: true

            // Empty State (when grid has 0 tiles)
            ColumnLayout {
                anchors.centerIn: parent
                spacing: 14
                visible: !root.currentGrid || root.currentGrid.count === 0

                Image {
                    source: "../icons/openMusic.png"
                    sourceSize.width: 56
                    sourceSize.height: 56
                    Layout.alignment: Qt.AlignHCenter
                    opacity: 0.6
                }

                Text {
                    text: root.currentGrid
                          ? qsTr("Tab '%1' is Empty").arg(projectController.tabModel.tabNameAt(projectController.tabModel.currentIndex))
                          : qsTr("No Soundboard Selected")
                    color: "#FFFFFF"
                    font.bold: true
                    font.pointSize: 16
                    Layout.alignment: Qt.AlignHCenter
                }

                Text {
                    text: qsTr("Drag and drop audio/video files here, or add tiles manually.")
                    color: "#7E8590"
                    font.pointSize: 11
                    Layout.alignment: Qt.AlignHCenter
                }

                Rectangle {
                    Layout.preferredWidth: 220
                    Layout.preferredHeight: 44
                    Layout.alignment: Qt.AlignHCenter
                    radius: 8
                    color: addBtnMouse.containsMouse ? "#3A2B50" : "#25282B"
                    border.color: "#8E2DE2"
                    border.width: 1

                    RowLayout {
                        anchors.centerIn: parent
                        spacing: 8
                        Image {
                            source: "../icons/add_player.png"
                            sourceSize.width: 22
                            sourceSize.height: 22
                            Layout.preferredWidth: 22
                            Layout.preferredHeight: 22
                            fillMode: Image.PreserveAspectFit
                        }
                        Text {
                            text: qsTr("Add Sound Tile (+)")
                            color: "#FFFFFF"
                            font.bold: true
                            font.pointSize: 11
                        }
                    }

                    MouseArea {
                        id: addBtnMouse
                        anchors.fill: parent
                        hoverEnabled: true
                        cursorShape: Qt.PointingHandCursor
                        onClicked: {
                            if (root.currentGrid) {
                                root.currentGrid.appendTile();
                            }
                        }
                    }
                }

                Rectangle {
                    Layout.preferredWidth: 260
                    Layout.preferredHeight: 38
                    Layout.alignment: Qt.AlignHCenter
                    radius: 8
                    color: importBtnMouse.containsMouse ? "#2E333B" : "#1F2126"
                    border.color: importBtnMouse.containsMouse ? "#8E2DE2" : "#3A3E42"
                    border.width: 1

                    RowLayout {
                        anchors.centerIn: parent
                        spacing: 8
                        Image {
                            source: "../icons/import_directory.png"
                            sourceSize.width: 18
                            sourceSize.height: 18
                            Layout.preferredWidth: 18
                            Layout.preferredHeight: 18
                            fillMode: Image.PreserveAspectFit
                        }
                        Text {
                            text: qsTr("Import Directory as Soundboard")
                            color: "#CCCCCC"
                            font.pointSize: 9.5
                        }
                    }

                    MouseArea {
                        id: importBtnMouse
                        anchors.fill: parent
                        hoverEnabled: true
                        cursorShape: Qt.PointingHandCursor
                        onClicked: root.importDirectoryRequested()
                    }
                }
            }

            // Empty Search Results State (when grid has tiles, but filter matches 0)
            ColumnLayout {
                anchors.centerIn: parent
                spacing: 12
                visible: root.currentGrid && root.currentGrid.count > 0 && root.isFiltering && root.filteredIndices.length === 0

                Text {
                    text: "🔍"
                    font.pointSize: 30
                    color: "#7E8590"
                    Layout.alignment: Qt.AlignHCenter
                }

                Text {
                    text: qsTr("No tiles matching \"%1\"").arg(root.searchText.trim())
                    color: "#FFFFFF"
                    font.bold: true
                    font.pointSize: 14
                    Layout.alignment: Qt.AlignHCenter
                }

                Text {
                    text: qsTr("Try searching by tile title, assigned hotkey, or audio filename.")
                    color: "#7E8590"
                    font.pointSize: 10
                    Layout.alignment: Qt.AlignHCenter
                }

                Rectangle {
                    Layout.preferredWidth: 160
                    Layout.preferredHeight: 36
                    Layout.alignment: Qt.AlignHCenter
                    radius: 8
                    color: clearFilterHover.hovered ? "#3A2B50" : "#25282B"
                    border.color: "#8E2DE2"
                    border.width: 1

                    HoverHandler {
                        id: clearFilterHover
                        cursorShape: Qt.PointingHandCursor
                    }

                    TapHandler {
                        onTapped: {
                            searchField.text = "";
                            searchField.forceActiveFocus();
                        }
                    }

                    Text {
                        anchors.centerIn: parent
                        text: qsTr("Clear Filter")
                        color: "#FFFFFF"
                        font.bold: true
                        font.pointSize: 10
                    }
                }
            }

            // Populated Grid of Sound Tiles with Touch-Friendly Scrollbars
            Flickable {
                id: soundboardFlickable
                objectName: "soundboardFlickable"
                anchors.fill: parent
                anchors.margins: 14
                visible: !root.isCompactListView && root.currentGrid && root.currentGrid.count > 0 && (!root.isFiltering || root.filteredIndices.length > 0)
                clip: true
                flickableDirection: Flickable.HorizontalAndVerticalFlick

                property real cellW: Math.max(160, 230 * root.tileScale)
                property real cellH: Math.max(170, 240 * root.tileScale)
                property bool showAddTile: !root.isFiltering
                property int visibleTileCount: root.filteredIndices.length
                property int totalTiles: root.currentGrid ? (visibleTileCount + (showAddTile ? 1 : 0)) : 0
                property int minCols: totalTiles >= 2 ? 2 : 1
                // Reserve 28px for vertical scrollbar to prevent cyclic layout jitter
                property int cols: Math.max(minCols, Math.floor((soundboardFlickable.width - 28) / cellW))

                readonly property bool vNeeded: soundboardGrid.height > soundboardFlickable.height
                readonly property bool hNeeded: soundboardGrid.width > (soundboardFlickable.width - (vNeeded ? 28 : 0))

                contentWidth: Math.max(soundboardFlickable.width, soundboardGrid.width + (vNeeded ? 28 : 0))
                contentHeight: Math.max(soundboardFlickable.height, soundboardGrid.height + (hNeeded ? 28 : 0))

                // Touch-Friendly Vertical ScrollBar (Oversized 28px width)
                ScrollBar.vertical: ScrollBar {
                    id: soundboardScrollbarV
                    objectName: "soundboardScrollbarV"
                    width: 28
                    policy: ScrollBar.AsNeeded
                    visible: soundboardFlickable.vNeeded
                    interactive: true
                    active: visible
                    bottomPadding: soundboardFlickable.hNeeded ? 28 : 0

                    background: Rectangle {
                        color: "#16181B"
                        radius: 6
                        border.color: "#2C3036"
                        border.width: 1
                        anchors.fill: parent
                        anchors.bottomMargin: soundboardFlickable.hNeeded ? 28 : 0
                    }

                    contentItem: Rectangle {
                        implicitWidth: 20
                        implicitHeight: 48
                        radius: 6
                        color: soundboardScrollbarV.pressed ? "#8E2DE2" : (soundboardScrollbarV.hovered ? "#5A6270" : "#3E434D")
                        border.color: soundboardScrollbarV.pressed ? "#FFFFFF" : "#555A64"
                        border.width: 1

                        // Grip Ridges for Touch Dragging
                        Column {
                            anchors.centerIn: parent
                            spacing: 3
                            Repeater {
                                model: 3
                                Rectangle {
                                    width: 10
                                    height: 2
                                    radius: 1
                                    color: soundboardScrollbarV.pressed ? "#E0C3FC" : "#7E8590"
                                    anchors.horizontalCenter: parent.horizontalCenter
                                }
                            }
                        }
                    }
                }

                // Touch-Friendly Horizontal ScrollBar (Oversized 28px height)
                ScrollBar.horizontal: ScrollBar {
                    id: soundboardScrollbarH
                    objectName: "soundboardScrollbarH"
                    height: 28
                    policy: ScrollBar.AsNeeded
                    visible: soundboardFlickable.hNeeded
                    interactive: true
                    active: visible
                    rightPadding: soundboardFlickable.vNeeded ? 28 : 0

                    background: Rectangle {
                        color: "#16181B"
                        radius: 6
                        border.color: "#2C3036"
                        border.width: 1
                        anchors.fill: parent
                        anchors.rightMargin: soundboardFlickable.vNeeded ? 28 : 0
                    }

                    contentItem: Rectangle {
                        implicitWidth: 48
                        implicitHeight: 20
                        radius: 6
                        color: soundboardScrollbarH.pressed ? "#8E2DE2" : (soundboardScrollbarH.hovered ? "#5A6270" : "#3E434D")
                        border.color: soundboardScrollbarH.pressed ? "#FFFFFF" : "#555A64"
                        border.width: 1

                        // Grip Ridges for Touch Dragging
                        Row {
                            anchors.centerIn: parent
                            spacing: 3
                            Repeater {
                                model: 3
                                Rectangle {
                                    width: 2
                                    height: 10
                                    radius: 1
                                    color: soundboardScrollbarH.pressed ? "#E0C3FC" : "#7E8590"
                                    anchors.verticalCenter: parent.verticalCenter
                                }
                            }
                        }
                    }
                }

                Grid {
                    id: soundboardGrid
                    columns: soundboardFlickable.cols

                    Repeater {
                        model: soundboardFlickable.totalTiles

                        delegate: Item {
                            id: delegateRoot
                            width: soundboardFlickable.cellW
                            height: soundboardFlickable.cellH

                            readonly property bool isAddTile: soundboardFlickable.showAddTile && (index === soundboardFlickable.visibleTileCount)
                            readonly property int realTileIndex: (!isAddTile && index < root.filteredIndices.length) ? root.filteredIndices[index] : -1

                            // 1. Existing Sound Tile
                            SoundTile {
                                visible: !delegateRoot.isAddTile
                                anchors.centerIn: parent
                                tile: (delegateRoot.isAddTile || delegateRoot.realTileIndex < 0) ? null : (root.currentGrid ? root.currentGrid.tileAt(delegateRoot.realTileIndex) : null)
                                tabIndex: (typeof projectController !== "undefined" && projectController.tabModel) ? projectController.tabModel.currentIndex : -1
                                tileIndex: delegateRoot.realTileIndex
                                dragOverlayParent: dragOverlayLayer
                                scaleFactor: root.tileScale
                                onLocateFileRequested: (t) => root.openLocateForTile(t)
                                onSettingsRequested: (t) => {
                                    tileDrawer.tile = t;
                                    tileDrawer.open();
                                }
                                onExtraFilesDropped: (extraUrls) => {
                                    if (root.currentGrid) {
                                        for (var i = 0; i < extraUrls.length; ++i) {
                                            var u = extraUrls[i];
                                            var newTile = root.currentGrid.appendTile();
                                            if (newTile) {
                                                newTile.filePath = u;
                                                var fn = u.substring(u.lastIndexOf('/') + 1);
                                                var dot = fn.lastIndexOf('.');
                                                if (dot > 0) fn = fn.substring(0, dot);
                                                newTile.displayName = fn;
                                            }
                                        }
                                    }
                                }
                            }

                            // 2. Add Sound Tile Card (inline in the grid flow)
                            Rectangle {
                                visible: delegateRoot.isAddTile
                                anchors.centerIn: parent
                                width: Math.max(150, 220 * root.tileScale)
                                height: Math.max(150, 230 * root.tileScale)
                                radius: 12
                                color: addDropArea.containsDrag ? "#1E824C" : (addMouse.containsMouse ? "#2A2536" : "#1F2126")
                                border.color: addDropArea.containsDrag ? "#2ECC71" : (addMouse.containsMouse ? "#8E2DE2" : "#353942")
                                border.width: addDropArea.containsDrag ? 2 : 1

                                ColumnLayout {
                                    anchors.centerIn: parent
                                    spacing: 8
                                    Rectangle {
                                        width: 42 * root.tileScale
                                        height: 42 * root.tileScale
                                        radius: 21 * root.tileScale
                                        color: (addMouse.containsMouse || addDropArea.containsDrag) ? "#8E2DE2" : "#2E3236"
                                        border.color: (addMouse.containsMouse || addDropArea.containsDrag) ? "#FFFFFF" : "#555A64"
                                        border.width: 1
                                        Layout.alignment: Qt.AlignHCenter

                                        Text {
                                            anchors.centerIn: parent
                                            text: "+"
                                            color: "#FFFFFF"
                                            font.pixelSize: Math.round(26 * root.tileScale)
                                            font.bold: true
                                        }
                                    }
                                    Text {
                                        text: addDropArea.containsDrag ? qsTr("Drop to Add New Tiles") : qsTr("Add Sound Tile")
                                        color: (addMouse.containsMouse || addDropArea.containsDrag) ? "#FFFFFF" : "#AAAAAA"
                                        font.bold: true
                                        font.pointSize: 10 * Math.max(0.8, root.tileScale * 0.9)
                                        Layout.alignment: Qt.AlignHCenter
                                    }
                                }

                                DropArea {
                                    id: addDropArea
                                    anchors.fill: parent
                                    enabled: delegateRoot.isAddTile
                                    onEntered: (drag) => {
                                        if (drag.hasUrls) drag.acceptProposedAction();
                                    }
                                    onDropped: (drop) => {
                                        if (drop.hasUrls && root.currentGrid) {
                                            for (var i = 0; i < drop.urls.length; ++i) {
                                                var url = drop.urls[i].toString();
                                                if (typeof projectController !== "undefined") {
                                                    url = projectController.normalizeLocalFilePath(url);
                                                } else if (url.indexOf("file://") === 0) {
                                                    url = decodeURIComponent(url.substring(7));
                                                }
                                                var tile = root.currentGrid.appendTile();
                                                if (tile) {
                                                    tile.filePath = url;
                                                    var filename = url.substring(url.lastIndexOf('/') + 1);
                                                    var dotIdx = filename.lastIndexOf('.');
                                                    if (dotIdx > 0) filename = filename.substring(0, dotIdx);
                                                    tile.displayName = filename;
                                                }
                                            }
                                            drop.acceptProposedAction();
                                        }
                                    }
                                }

                                MouseArea {
                                    id: addMouse
                                    anchors.fill: parent
                                    enabled: delegateRoot.isAddTile
                                    hoverEnabled: true
                                    cursorShape: Qt.PointingHandCursor
                                    onClicked: {
                                        if (root.currentGrid) {
                                            root.currentGrid.appendTile();
                                        }
                                    }
                                }
                            }
                        }
                    }
                }

                // Corner filler when both scrollbars are visible
                Rectangle {
                    anchors.right: parent.right
                    anchors.bottom: parent.bottom
                    width: 28
                    height: 28
                    color: "#16181B"
                    border.color: "#2C3036"
                    border.width: 1
                    visible: soundboardScrollbarV.visible && soundboardScrollbarH.visible
                    z: 10
                }
            }

            // Optional Compact List View (Dense Library View for Large Sound Banks)
            ListView {
                id: compactListView
                objectName: "compactListView"
                anchors.fill: parent
                anchors.margins: 14
                spacing: 6
                clip: true
                visible: root.isCompactListView && root.currentGrid && root.currentGrid.count > 0 && (!root.isFiltering || root.filteredIndices.length > 0)
                model: root.filteredIndices

                ScrollBar.vertical: ScrollBar {
                    width: 12
                    policy: ScrollBar.AsNeeded
                }

                delegate: Rectangle {
                    id: listRow
                    required property int modelData
                    readonly property int realTileIndex: modelData
                    readonly property var rowTile: root.currentGrid ? root.currentGrid.tileAt(realTileIndex) : null
                    readonly property bool isPlaying: rowTile && rowTile.playbackState === 1
                    readonly property bool isMissing: rowTile && rowTile.isFileMissing
                    readonly property color accentCol: (rowTile && rowTile.color && rowTile.color.length > 0 && rowTile.color !== "#3A3D40")
                                                       ? rowTile.color : "#8E2DE2"

                    width: compactListView.width - 16
                    height: 48
                    radius: 7
                    color: rowHover.hovered ? "#24282E" : "#1E2125"
                    border.color: isPlaying ? "#2ECC71" : (isMissing ? "#F59E0B" : (rowHover.hovered ? "#4B525E" : "#2D3138"))
                    border.width: (isPlaying || isMissing) ? 2 : 1
                    clip: true

                    HoverHandler { id: rowHover }

                    // Playback progress fill behind row
                    Rectangle {
                        anchors.left: parent.left
                        anchors.top: parent.top
                        anchors.bottom: parent.bottom
                        width: (rowTile && rowTile.durationMs > 0 && rowTile.playbackState !== 0)
                               ? Math.round(parent.width * Math.max(0, Math.min(1, rowTile.positionMs / rowTile.durationMs)))
                               : 0
                        color: listRow.isPlaying ? "#2ECC71" : listRow.accentCol
                        opacity: 0.14
                        visible: width > 0
                    }

                    RowLayout {
                        anchors.fill: parent
                        anchors.leftMargin: 8
                        anchors.rightMargin: 8
                        spacing: 10

                        // Drag grip for Drag-to-Tab
                        Item {
                            Layout.preferredWidth: 16
                            Layout.preferredHeight: 30

                            Text {
                                anchors.centerIn: parent
                                text: "⋮⋮"
                                color: rowGripHover.hovered || rowGripMouse.drag.active ? "#E0C3FC" : "#6B7280"
                                font.bold: true
                                font.pointSize: 10
                            }
                            HoverHandler {
                                id: rowGripHover
                                cursorShape: rowGripMouse.pressed ? Qt.ClosedHandCursor : Qt.OpenHandCursor
                            }
                            MouseArea {
                                id: rowGripMouse
                                anchors.fill: parent
                                drag.target: rowDragProxy
                                drag.threshold: 4
                                onPressed: (mouse) => {
                                    var pt = mapToItem(dragOverlayLayer, mouse.x, mouse.y);
                                    rowDragProxy.copyMode = (mouse.modifiers & Qt.ControlModifier) !== 0;
                                    rowDragProxy.x = pt.x - rowDragProxy.width / 2;
                                    rowDragProxy.y = pt.y - rowDragProxy.height / 2;
                                }
                                onReleased: rowDragProxy.Drag.drop()
                            }
                            Rectangle {
                                id: rowDragProxy
                                visible: rowGripMouse.drag.active
                                parent: dragOverlayLayer
                                width: Math.min(220, Math.max(130, rowProxyTxt.implicitWidth + 32))
                                height: 34
                                radius: 8
                                z: 999
                                color: copyMode ? "#064E3B" : "#2D1E42"
                                border.color: copyMode ? "#10B981" : "#A855F7"
                                border.width: 2
                                readonly property int sourceTabIndex: (typeof projectController !== "undefined" && projectController.tabModel) ? projectController.tabModel.currentIndex : -1
                                readonly property int sourceTileIndex: listRow.realTileIndex
                                property bool copyMode: false
                                Drag.active: rowGripMouse.drag.active
                                Drag.keys: ["caster-tile"]
                                Drag.hotSpot.x: width / 2
                                Drag.hotSpot.y: height / 2
                                Text {
                                    id: rowProxyTxt
                                    anchors.centerIn: parent
                                    text: (rowDragProxy.copyMode ? "Copy: " : "Move: ") + (listRow.rowTile ? listRow.rowTile.displayName : "")
                                    color: "#FFFFFF"
                                    font.bold: true
                                    font.pointSize: 9
                                }
                            }
                        }

                        // Color accent bar
                        Rectangle {
                            width: 4
                            height: 28
                            radius: 2
                            color: listRow.isPlaying ? "#2ECC71" : (listRow.isMissing ? "#F59E0B" : listRow.accentCol)
                        }

                        // Play / Stop Button
                        Rectangle {
                            width: 30
                            height: 30
                            radius: 15
                            color: listRow.isPlaying ? "#27AE60" : (rowPlayHover.hovered ? "#8E2DE2" : "#2B3038")
                            border.color: listRow.isPlaying ? "#2ECC71" : "#454B54"
                            border.width: 1
                            HoverHandler {
                                id: rowPlayHover
                                cursorShape: Qt.PointingHandCursor
                            }
                            TapHandler {
                                onTapped: {
                                    if (!listRow.rowTile) return;
                                    if (!listRow.rowTile.filePath || listRow.rowTile.filePath.length === 0) {
                                        tileDrawer.tile = listRow.rowTile;
                                        tileDrawer.open();
                                    } else {
                                        listRow.rowTile.trigger();
                                    }
                                }
                            }
                            Text {
                                anchors.centerIn: parent
                                text: listRow.isPlaying ? "❚❚" : "▶"
                                color: "#FFFFFF"
                                font.bold: true
                                font.pointSize: listRow.isPlaying ? 9 : 11
                            }
                        }

                        // Title + Badges
                        RowLayout {
                            Layout.fillWidth: true
                            spacing: 6

                            Text {
                                text: listRow.rowTile ? (listRow.rowTile.displayName.length > 0 ? listRow.rowTile.displayName : qsTr("Empty Sound")) : qsTr("Empty")
                                color: listRow.isMissing ? "#FDE68A" : "#FFFFFF"
                                font.bold: true
                                font.pointSize: 10
                                elide: Text.ElideRight
                                Layout.fillWidth: true
                            }

                            Rectangle {
                                visible: listRow.isMissing
                                implicitWidth: rowMissingTxt.implicitWidth + 10
                                implicitHeight: 20
                                radius: 4
                                color: "#451A03"
                                border.color: "#F59E0B"
                                border.width: 1
                                Text { id: rowMissingTxt; anchors.centerIn: parent; text: qsTr("⚠ Missing"); color: "#FCD34D"; font.bold: true; font.pointSize: 7.5 }
                            }

                            Rectangle {
                                visible: listRow.isMissing
                                implicitWidth: rowLocateTxt.implicitWidth + 12
                                implicitHeight: 20
                                radius: 4
                                color: rowLocHover.hovered ? "#8E2DE2" : "#2D2246"
                                border.color: "#A855F7"
                                border.width: 1
                                HoverHandler { id: rowLocHover; cursorShape: Qt.PointingHandCursor }
                                TapHandler { onTapped: root.openLocateForTile(listRow.rowTile) }
                                Text { id: rowLocateTxt; anchors.centerIn: parent; text: qsTr("Locate…"); color: "#FFFFFF"; font.bold: true; font.pointSize: 7.5 }
                            }

                            Rectangle {
                                visible: listRow.rowTile && listRow.rowTile.isLooped
                                implicitWidth: 20; implicitHeight: 20; radius: 4
                                color: "#2D2246"; border.color: "#8E2DE2"; border.width: 1
                                Text { anchors.centerIn: parent; text: "🔁"; font.pixelSize: 10 }
                            }

                            Rectangle {
                                visible: listRow.rowTile && (listRow.rowTile.fadeInMs > 0 || listRow.rowTile.fadeOutMs > 0)
                                implicitWidth: rowFadeTxt.implicitWidth + 8; implicitHeight: 20; radius: 4
                                color: "#231B33"; border.color: "#7C3AED"; border.width: 1
                                Text { id: rowFadeTxt; anchors.centerIn: parent; text: qsTr("Fade"); color: "#E0C3FC"; font.bold: true; font.pointSize: 7 }
                            }
                        }

                        // Hotkey Pill
                        Rectangle {
                            visible: listRow.rowTile && listRow.rowTile.hotkey && listRow.rowTile.hotkey.length > 0
                            implicitWidth: Math.max(28, rowHkText.implicitWidth + 12)
                            implicitHeight: 22
                            radius: 4
                            color: "#252930"
                            border.color: listRow.accentCol
                            border.width: 1
                            Text {
                                id: rowHkText
                                anchors.centerIn: parent
                                text: listRow.rowTile ? listRow.rowTile.hotkey : ""
                                color: "#FFFFFF"
                                font.bold: true
                                font.pointSize: 8.5
                            }
                        }

                        // Duration Readout
                        Text {
                            Layout.preferredWidth: 86
                            horizontalAlignment: Text.AlignRight
                            text: root.formatRowTime(listRow.rowTile ? listRow.rowTile.positionMs : 0) + " / " + root.formatRowTime(listRow.rowTile ? listRow.rowTile.durationMs : 0)
                            color: listRow.isPlaying ? "#2ECC71" : "#8E96A0"
                            font.family: "Monospace"
                            font.pointSize: 8.5
                        }

                        // Inline Volume Slider + %
                        Slider {
                            Layout.preferredWidth: 90
                            from: 0.0
                            to: 1.0
                            stepSize: 0.02
                            value: listRow.rowTile ? listRow.rowTile.volume : 1.0
                            onMoved: {
                                if (listRow.rowTile) listRow.rowTile.volume = value;
                            }
                        }
                        Text {
                            Layout.preferredWidth: 36
                            horizontalAlignment: Text.AlignRight
                            text: Math.round((listRow.rowTile ? listRow.rowTile.volume : 1.0) * 100) + "%"
                            color: "#D1D5DB"
                            font.family: "Monospace"
                            font.pointSize: 8.5
                        }

                        // Settings Cog
                        Button {
                            Layout.preferredWidth: 28
                            Layout.preferredHeight: 28
                            flat: true
                            onClicked: {
                                if (listRow.rowTile) {
                                    tileDrawer.tile = listRow.rowTile;
                                    tileDrawer.open();
                                }
                            }
                            background: Rectangle {
                                radius: 5
                                color: parent.hovered ? "#3E444E" : "transparent"
                            }
                            contentItem: Image {
                                source: "../icons/cog.png"
                                sourceSize.width: 16
                                sourceSize.height: 16
                                anchors.centerIn: parent
                            }
                        }
                    }
                }

                footer: Item {
                    visible: !root.isFiltering
                    width: compactListView.width - 16
                    height: visible ? 44 : 0
                    Rectangle {
                        anchors.fill: parent
                        anchors.topMargin: 6
                        radius: 7
                        color: listAddHover.hovered ? "#2A2536" : "#1B1E22"
                        border.color: listAddHover.hovered ? "#8E2DE2" : "#2D3138"
                        border.width: 1
                        HoverHandler { id: listAddHover; cursorShape: Qt.PointingHandCursor }
                        TapHandler {
                            onTapped: {
                                if (root.currentGrid) root.currentGrid.appendTile();
                            }
                        }
                        Text {
                            anchors.centerIn: parent
                            text: qsTr("+ Add Sound Tile")
                            color: listAddHover.hovered ? "#FFFFFF" : "#9CA3AF"
                            font.bold: true
                            font.pointSize: 9.5
                        }
                    }
                }
            }

            // Background drop area (for dropping onto empty grid space behind tiles)
            DropArea {
                id: backgroundDropArea
                anchors.fill: parent
                z: -1
                onEntered: (drag) => {
                    if (drag.hasUrls) drag.acceptProposedAction();
                }
                onDropped: (drop) => {
                    if (drop.hasUrls && root.currentGrid) {
                        for (var i = 0; i < drop.urls.length; ++i) {
                            var url = drop.urls[i].toString();
                            if (typeof projectController !== "undefined") {
                                url = projectController.normalizeLocalFilePath(url);
                            } else if (url.indexOf("file://") === 0) {
                                url = decodeURIComponent(url.substring(7));
                            }
                            var tile = root.currentGrid.appendTile();
                            if (tile) {
                                tile.filePath = url;
                                var filename = url.substring(url.lastIndexOf('/') + 1);
                                var dotIdx = filename.lastIndexOf('.');
                                if (dotIdx > 0) filename = filename.substring(0, dotIdx);
                                tile.displayName = filename;
                            }
                        }
                        drop.acceptProposedAction();
                    }
                }
            }
        }
    }

    // Floating overlay layer for cross-tab tile drag proxies
    Item {
        id: dragOverlayLayer
        anchors.fill: parent
        z: 50
    }

    // Locate Single Missing Audio File Dialog
    FileDialog {
        id: locateTileFileDialog
        title: qsTr("Locate Moved Audio File")
        nameFilters: [
            qsTr("Media files (*.wav *.mp3 *.ogg *.flac *.m4a *.opus *.aac *.mp4 *.mkv *.webm *.avi)"),
            qsTr("All files (*)")
        ]
        onAccepted: {
            if (root.pendingLocateTile) {
                var p = selectedFile.toString();
                if (p.indexOf("file://") === 0) {
                    p = decodeURIComponent(p.substring(7));
                }
                root.pendingLocateTile.filePath = p;
                if (typeof projectController !== "undefined") {
                    projectController.refreshMissingFiles();
                }
                root.pendingLocateTile = null;
            }
        }
    }

    // Relocate Missing Files Folder Dialog
    FolderDialog {
        id: relocateFolderDialog
        title: qsTr("Select Folder Containing Moved Audio Files")
        onAccepted: {
            if (typeof projectController !== "undefined") {
                var recovered = projectController.relocateMissingFilesInFolder(selectedFolder.toString());
                if (recovered > 0) {
                    root.recoveryToastText = qsTr("Relinked %1 missing file(s).").arg(recovered);
                    recoveryToastTimer.restart();
                } else {
                    root.recoveryToastText = qsTr("No matching filenames found in selected folder.");
                    recoveryToastTimer.restart();
                }
            }
        }
    }

    // Sound Tile Properties Drawer / Modal Dialog
    SoundTileDrawer {
        id: tileDrawer
        onRemoveTileRequested: (t) => {
            if (!t || !root.currentGrid) return;
            for (var i = 0; i < root.currentGrid.count; ++i) {
                if (root.currentGrid.tileAt(i) === t) {
                    root.currentGrid.removeTile(i);
                    break;
                }
            }
        }
    }

    function requestCloseTab(index) {
        if (!projectController || !projectController.tabModel) return;
        if (projectController.tabModel.count <= 1) return;
        if (index < 0 || index >= projectController.tabModel.count) return;

        deleteTabDialog.targetIndex = index;
        deleteTabDialog.tabName = projectController.tabModel.tabNameAt(index);
        var g = projectController.tabModel.gridModelAt(index);
        deleteTabDialog.tileCount = g ? g.count : 0;
        deleteTabDialog.open();
    }

    function requestRenameCurrentTab() {
        if (!projectController || !projectController.tabModel) return;
        var idx = projectController.tabModel.currentIndex;
        if (idx >= 0 && idx < projectController.tabModel.count) {
            renameDialog.targetIndex = idx;
            renameField.text = projectController.tabModel.tabNameAt(idx);
            renameDialog.open();
        }
    }

    function requestSetTabHotkey(index) {
        if (!projectController || !projectController.tabModel) return;
        if (index < 0 || index >= projectController.tabModel.count) return;

        tabHotkeyPromptDialog.targetIndex = index;
        tabHotkeyPromptDialog.tabName = projectController.tabModel.tabNameAt(index);
        tabHotkeyPromptDialog.pendingSequence = projectController.tabModel.tabHotkeyAt(index);
        tabHotkeyPromptDialog.pendingModifiers = "";
        tabHotkeyPromptDialog.open();
    }

    // Rename Tab Dialog
    Dialog {
        id: renameDialog
        parent: Overlay.overlay
        anchors.centerIn: parent
        modal: true
        closePolicy: Popup.CloseOnEscape | Popup.CloseOnPressOutside
        implicitWidth: 380
        topPadding: 16
        bottomPadding: 16
        leftPadding: 20
        rightPadding: 20

        property int targetIndex: -1

        background: Rectangle {
            color: "#202327"
            radius: 10
            border.color: "#343940"
            border.width: 1
        }

        header: Rectangle {
            implicitHeight: 46
            height: 46
            color: "#181A1D"
            radius: 10
            Text {
                anchors.left: parent.left
                anchors.leftMargin: 16
                anchors.verticalCenter: parent.verticalCenter
                text: qsTr("Rename Soundboard Tab")
                color: "#FFFFFF"
                font.bold: true
                font.pointSize: 11
            }
        }

        contentItem: ColumnLayout {
            spacing: 10
            Text {
                text: qsTr("Enter new name for tab:")
                color: "#AAAAAA"
                font.pointSize: 10
            }
            TextField {
                id: renameField
                Layout.fillWidth: true
                Layout.preferredHeight: 38
                selectByMouse: true
                color: "#FFFFFF"
                font.pointSize: 10
                background: Rectangle {
                    color: "#282C32"
                    radius: 6
                    border.color: renameField.activeFocus ? "#8E2DE2" : "#454B54"
                    border.width: renameField.activeFocus ? 2 : 1
                }
                onAccepted: {
                    renameDialog.applyRename();
                }
            }
        }

        footer: Rectangle {
            implicitHeight: 52
            height: 52
            color: "#181A1D"
            radius: 10
            RowLayout {
                anchors.fill: parent
                anchors.margins: 10
                spacing: 8
                Item { Layout.fillWidth: true }
                Button {
                    text: qsTr("Cancel")
                    Layout.preferredWidth: 80
                    Layout.preferredHeight: 34
                    onClicked: renameDialog.close()
                    contentItem: Text {
                        text: parent.text
                        color: "#FFFFFF"
                        horizontalAlignment: Text.AlignHCenter
                        verticalAlignment: Text.AlignVCenter
                    }
                    background: Rectangle {
                        color: parent.hovered ? "#3A3F47" : "#282C32"
                        radius: 6
                    }
                }
                Button {
                    text: qsTr("Save")
                    Layout.preferredWidth: 80
                    Layout.preferredHeight: 34
                    onClicked: renameDialog.applyRename()
                    contentItem: Text {
                        text: parent.text
                        color: "#FFFFFF"
                        font.bold: true
                        horizontalAlignment: Text.AlignHCenter
                        verticalAlignment: Text.AlignVCenter
                    }
                    background: Rectangle {
                        color: parent.hovered ? "#9D3BF0" : "#8E2DE2"
                        radius: 6
                    }
                }
            }
        }

        function applyRename() {
            if (targetIndex >= 0 && projectController && projectController.tabModel && renameField.text.trim().length > 0) {
                projectController.tabModel.renameTab(targetIndex, renameField.text.trim());
            }
            close();
        }
    }

    // Delete Tab Confirmation Dialog
    Dialog {
        id: deleteTabDialog
        parent: Overlay.overlay
        anchors.centerIn: parent
        modal: true
        closePolicy: Popup.CloseOnEscape | Popup.CloseOnPressOutside
        implicitWidth: 420
        topPadding: 20
        bottomPadding: 20
        leftPadding: 24
        rightPadding: 24

        property int targetIndex: -1
        property string tabName: ""
        property int tileCount: 0

        background: Rectangle {
            color: "#202327"
            radius: 10
            border.color: "#343940"
            border.width: 1
        }

        header: Rectangle {
            implicitHeight: 46
            height: 46
            color: "#181A1D"
            radius: 10
            RowLayout {
                anchors.fill: parent
                anchors.leftMargin: 16
                anchors.rightMargin: 16
                Text {
                    text: qsTr("Delete Soundboard Tab")
                    color: "#E74C3C"
                    font.bold: true
                    font.pointSize: 11
                }
            }
        }

        contentItem: ColumnLayout {
            spacing: 12

            Text {
                text: deleteTabDialog.tileCount > 0
                    ? qsTr("Are you sure you want to delete tab \"%1\" and all %2 sound tile(s) inside it?").arg(deleteTabDialog.tabName).arg(deleteTabDialog.tileCount)
                    : qsTr("Are you sure you want to delete tab \"%1\"?").arg(deleteTabDialog.tabName)
                color: "#FFFFFF"
                font.pointSize: 10
                wrapMode: Text.WordWrap
                Layout.fillWidth: true
                Layout.maximumWidth: 370
            }

            Text {
                text: qsTr("This action cannot be undone.")
                color: "#E74C3C"
                font.pointSize: 8.5
            }
        }

        footer: Rectangle {
            implicitHeight: 52
            height: 52
            color: "#181A1D"
            radius: 10

            RowLayout {
                anchors.fill: parent
                anchors.leftMargin: 14
                anchors.rightMargin: 14
                spacing: 10

                Item { Layout.fillWidth: true }

                Button {
                    text: qsTr("Cancel")
                    Layout.preferredWidth: 80
                    Layout.preferredHeight: 34
                    onClicked: deleteTabDialog.close()
                    contentItem: Text {
                        text: parent.text
                        color: "#FFFFFF"
                        horizontalAlignment: Text.AlignHCenter
                        verticalAlignment: Text.AlignVCenter
                    }
                    background: Rectangle {
                        color: parent.hovered ? "#3A3F47" : "#282C32"
                        radius: 6
                    }
                }

                Button {
                    text: qsTr("Delete Tab")
                    Layout.preferredWidth: 100
                    Layout.preferredHeight: 34
                    onClicked: {
                        if (deleteTabDialog.targetIndex >= 0 && projectController && projectController.tabModel) {
                            projectController.tabModel.removeTab(deleteTabDialog.targetIndex);
                        }
                        deleteTabDialog.close();
                    }
                    contentItem: Text {
                        text: parent.text
                        color: "#FFFFFF"
                        font.bold: true
                        horizontalAlignment: Text.AlignHCenter
                        verticalAlignment: Text.AlignVCenter
                    }
                    background: Rectangle {
                        color: parent.hovered ? "#C0392B" : "#E74C3C"
                        radius: 6
                    }
                }
            }
        }
    }

    // Tab Hotkey Capture Prompt Dialog
    Dialog {
        id: tabHotkeyPromptDialog
        parent: Overlay.overlay
        anchors.centerIn: parent
        modal: true
        closePolicy: Popup.CloseOnEscape | Popup.CloseOnPressOutside
        implicitWidth: 520
        width: Math.min(520, parent ? parent.width - 40 : 520)
        topPadding: 16
        bottomPadding: 16
        leftPadding: 24
        rightPadding: 24

        property int targetIndex: -1
        property string tabName: ""
        property string pendingSequence: ""
        property string pendingModifiers: ""

        onOpened: {
            if (typeof hotkeyManager !== "undefined") {
                hotkeyManager.isMuted = true;
            }
            tabCaptureArea.forceActiveFocus();
        }

        onClosed: {
            if (typeof hotkeyManager !== "undefined") {
                hotkeyManager.isMuted = false;
            }
        }

        background: Rectangle {
            color: "#202327"
            radius: 10
            border.color: "#3B424D"
            border.width: 1
        }

        header: Rectangle {
            implicitHeight: 48
            color: "#181A1D"
            radius: 10
            border.color: "#3B424D"
            border.width: 1

            // Flatten bottom corners to seamlessly merge with dialog body
            Rectangle {
                anchors.bottom: parent.bottom
                width: parent.width
                height: 10
                color: "#181A1D"
            }

            // Bottom border divider
            Rectangle {
                anchors.bottom: parent.bottom
                width: parent.width
                height: 1
                color: "#2E333B"
            }

            RowLayout {
                anchors.fill: parent
                anchors.leftMargin: 16
                anchors.rightMargin: 16
                spacing: 8

                Text {
                    text: "⌨"
                    font.pointSize: 13
                    color: "#8E2DE2"
                }

                Text {
                    text: qsTr("Register Shortcut for Tab \"%1\"").arg(tabHotkeyPromptDialog.tabName)
                    color: "#FFFFFF"
                    font.bold: true
                    font.pointSize: 11
                    Layout.fillWidth: true
                    elide: Text.ElideRight
                }
            }
        }

        contentItem: Item {
            id: tabCaptureArea
            implicitWidth: 472
            implicitHeight: tabCol.implicitHeight
            focus: true

            Keys.priority: Keys.BeforeItem
            Keys.enabled: true
            Keys.onPressed: (event) => {
                event.accepted = true;

                // Escape cancels dialog
                if (event.key === Qt.Key_Escape && event.modifiers === Qt.NoModifier) {
                    tabHotkeyPromptDialog.close();
                    return;
                }

                // Enter applies sequence
                if ((event.key === Qt.Key_Return || event.key === Qt.Key_Enter) && event.modifiers === Qt.NoModifier) {
                    tabHotkeyPromptDialog.applyHotkey();
                    return;
                }

                // Modifier only
                if (event.key === Qt.Key_Control || event.key === Qt.Key_Shift || event.key === Qt.Key_Alt || event.key === Qt.Key_Meta) {
                    if (typeof hotkeyManager !== "undefined") {
                        tabHotkeyPromptDialog.pendingModifiers = hotkeyManager.modifiersToString(event.modifiers);
                    }
                    return;
                }

                // Complete combination
                if (typeof hotkeyManager !== "undefined") {
                    var seq = hotkeyManager.keySequenceToString(event.key, event.modifiers);
                    if (seq && seq.length > 0) {
                        tabHotkeyPromptDialog.pendingSequence = seq;
                        tabHotkeyPromptDialog.pendingModifiers = "";
                    }
                }
            }

            Keys.onReleased: (event) => {
                if (event.key === Qt.Key_Control || event.key === Qt.Key_Shift || event.key === Qt.Key_Alt || event.key === Qt.Key_Meta) {
                    if (tabHotkeyPromptDialog.pendingSequence.length === 0) {
                        tabHotkeyPromptDialog.pendingModifiers = "";
                    }
                }
            }

            MouseArea {
                anchors.fill: parent
                onClicked: tabCaptureArea.forceActiveFocus()
            }

            ColumnLayout {
                id: tabCol
                anchors.fill: parent
                spacing: 12

                Text {
                    text: qsTr("Press the key combination you wish to use to switch to this soundboard tab:")
                    color: "#AAAAAA"
                    font.pointSize: 9.5
                    wrapMode: Text.WordWrap
                    Layout.fillWidth: true
                }

                // Key Combination Display Badge
                Rectangle {
                    Layout.fillWidth: true
                    Layout.preferredHeight: 56
                    radius: 8
                    color: "#16181B"
                    border.color: tabHotkeyPromptDialog.pendingSequence.length > 0 ? "#8E2DE2" : (tabHotkeyPromptDialog.pendingModifiers.length > 0 ? "#A855F7" : "#2C3036")
                    border.width: tabHotkeyPromptDialog.pendingSequence.length > 0 ? 2 : 1

                    RowLayout {
                        anchors.centerIn: parent
                        spacing: 8

                        Text {
                            text: {
                                if (tabHotkeyPromptDialog.pendingSequence.length > 0) {
                                    return tabHotkeyPromptDialog.pendingSequence;
                                }
                                if (tabHotkeyPromptDialog.pendingModifiers.length > 0) {
                                    return tabHotkeyPromptDialog.pendingModifiers;
                                }
                                return qsTr("Listening... Press any key or combination");
                            }
                            color: tabHotkeyPromptDialog.pendingSequence.length > 0 ? "#FFFFFF" : (tabHotkeyPromptDialog.pendingModifiers.length > 0 ? "#D19CF7" : "#7E8590")
                            font.bold: tabHotkeyPromptDialog.pendingSequence.length > 0
                            font.pointSize: 13
                        }
                    }
                }

                RowLayout {
                    Layout.fillWidth: true
                    Text {
                        text: {
                            var defKey = (tabHotkeyPromptDialog.targetIndex >= 0 && tabHotkeyPromptDialog.targetIndex < 9)
                                ? qsTr("Default shortcut: Alt+%1").arg(tabHotkeyPromptDialog.targetIndex + 1)
                                : "";
                            return defKey;
                        }
                        color: "#7E8590"
                        font.pointSize: 8.5
                    }
                    Item { Layout.fillWidth: true }
                    Text {
                        text: qsTr("e.g. F1, F2, Alt+1, Ctrl+1")
                        color: "#606670"
                        font.pointSize: 8.5
                    }
                }
            }
        }

        footer: Rectangle {
            implicitHeight: 54
            color: "#181A1D"
            radius: 10
            border.color: "#3B424D"
            border.width: 1

            // Flatten top corners to seamlessly merge with dialog body
            Rectangle {
                anchors.top: parent.top
                width: parent.width
                height: 10
                color: "#181A1D"
            }

            // Top border divider
            Rectangle {
                anchors.top: parent.top
                width: parent.width
                height: 1
                color: "#2E333B"
            }

            RowLayout {
                anchors.fill: parent
                anchors.leftMargin: 16
                anchors.rightMargin: 16
                spacing: 10

                Button {
                    text: qsTr("Clear")
                    Layout.preferredWidth: 80
                    Layout.preferredHeight: 34
                    onClicked: {
                        tabHotkeyPromptDialog.pendingSequence = "";
                        tabHotkeyPromptDialog.pendingModifiers = "";
                        tabHotkeyPromptDialog.applyHotkey();
                    }
                    contentItem: Text {
                        text: parent.text
                        color: "#E74C3C"
                        horizontalAlignment: Text.AlignHCenter
                        verticalAlignment: Text.AlignVCenter
                    }
                    background: Rectangle {
                        color: parent.hovered ? "#3A2828" : "#282224"
                        radius: 6
                    }
                }

                Item { Layout.fillWidth: true }

                Button {
                    text: qsTr("Cancel")
                    Layout.preferredWidth: 80
                    Layout.preferredHeight: 34
                    onClicked: tabHotkeyPromptDialog.close()
                    contentItem: Text {
                        text: parent.text
                        color: "#FFFFFF"
                        horizontalAlignment: Text.AlignHCenter
                        verticalAlignment: Text.AlignVCenter
                    }
                    background: Rectangle {
                        color: parent.hovered ? "#3A3F47" : "#282C32"
                        radius: 6
                    }
                }

                Button {
                    text: qsTr("Save")
                    Layout.preferredWidth: 80
                    Layout.preferredHeight: 34
                    onClicked: tabHotkeyPromptDialog.applyHotkey()
                    contentItem: Text {
                        text: parent.text
                        color: "#FFFFFF"
                        font.bold: true
                        horizontalAlignment: Text.AlignHCenter
                        verticalAlignment: Text.AlignVCenter
                    }
                    background: Rectangle {
                        color: parent.hovered ? "#9D3BF0" : "#8E2DE2"
                        radius: 6
                    }
                }
            }
        }

        function applyHotkey() {
            if (targetIndex >= 0 && projectController && projectController.tabModel) {
                projectController.tabModel.setTabHotkey(targetIndex, pendingSequence);
            }
            close();
        }
    }

    Component.onCompleted: {
        if (typeof openDeleteTabPromptOnStart !== "undefined" && openDeleteTabPromptOnStart) {
            root.requestCloseTab(1);
        }
        if (typeof openTabHotkeyPromptOnStart !== "undefined" && openTabHotkeyPromptOnStart) {
            root.requestSetTabHotkey(0);
        }
        if (typeof openDrawerOnStart !== "undefined" && openDrawerOnStart) {
            if (root.currentGrid && root.currentGrid.count > 0) {
                var idx = (typeof drawerTileIndex !== "undefined") ? drawerTileIndex : 0;
                tileDrawer.tile = root.currentGrid.tileAt(Math.max(0, Math.min(root.currentGrid.count - 1, idx)));
                tileDrawer.open();
            }
        }
    }
}
