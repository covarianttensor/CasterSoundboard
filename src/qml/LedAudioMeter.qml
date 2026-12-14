import QtQuick
import QtQuick.Layouts

ColumnLayout {
    id: root

    property real level: 0.0
    property real peak: 0.0
    property int segmentCount: 28
    property string mode: "mic"
    property bool active: true
    property bool ducked: false
    property bool showScale: true
    property string inactiveText: ""
    property int barHeight: 15

    readonly property int litSegments: root.active
        ? Math.max(0, Math.min(root.segmentCount, Math.round(root.level * root.segmentCount)))
        : 0
    readonly property int peakSegment: (root.active && root.peak > 0.03)
        ? Math.max(0, Math.min(root.segmentCount - 1, Math.round(root.peak * root.segmentCount) - 1))
        : -1

    spacing: 2

    Rectangle {
        id: track
        Layout.fillWidth: true
        Layout.preferredHeight: root.barHeight
        implicitHeight: root.barHeight
        radius: 4
        color: "#131518"
        border.color: "#2C3036"
        border.width: 1

        Row {
            id: segRow
            anchors.fill: parent
            anchors.leftMargin: 3
            anchors.rightMargin: 3
            anchors.topMargin: 2.5
            anchors.bottomMargin: 2.5
            spacing: 2

            readonly property real segWidth: Math.max(
                2,
                (width - Math.max(0, root.segmentCount - 1) * spacing) / Math.max(1, root.segmentCount)
            )

            Repeater {
                model: root.segmentCount

                Rectangle {
                    required property int index

                    readonly property real ratio: index / Math.max(1, root.segmentCount)
                    readonly property bool isLit: root.active && (index < root.litSegments || index === root.peakSegment)
                    readonly property color onColor: {
                        if (ratio >= 0.88) return "#E74C3C";
                        if (root.mode === "monitor") {
                            return ratio >= 0.68 ? "#F97316" : "#F59E0B";
                        }
                        if (ratio >= 0.72) return "#F59E0B";
                        if (root.mode === "sfx" && ratio < 0.50) {
                            return root.ducked ? "#D97706" : "#8E2DE2";
                        }
                        return "#10B981";
                    }

                    width: segRow.segWidth
                    height: segRow.height
                    radius: 1.5
                    color: isLit ? onColor : "#252930"
                    opacity: (isLit || root.active) ? 1.0 : 0.65
                }
            }
        }

        Text {
            anchors.centerIn: parent
            text: root.inactiveText
            visible: !root.active && root.inactiveText.length > 0
            color: "#8E96A0"
            font.pixelSize: Math.max(9, Math.min(11, root.barHeight - 4))
            elide: Text.ElideRight
        }
    }

    RowLayout {
        Layout.fillWidth: true
        visible: root.showScale
        spacing: 0

        Text { text: "-48"; color: "#6B7280"; font.family: "Monospace"; font.pointSize: 7 }
        Item { Layout.fillWidth: true }
        Text { text: "-24"; color: "#6B7280"; font.family: "Monospace"; font.pointSize: 7 }
        Item { Layout.fillWidth: true }
        Text { text: "-12"; color: "#6B7280"; font.family: "Monospace"; font.pointSize: 7 }
        Item { Layout.fillWidth: true }
        Text { text: "-6"; color: "#6B7280"; font.family: "Monospace"; font.pointSize: 7 }
        Item { Layout.fillWidth: true }
        Text { text: "0 dB"; color: "#6B7280"; font.family: "Monospace"; font.pointSize: 7 }
    }
}
