import QtQuick
import QtQuick.Controls.Basic
import QtQuick.Dialogs
import QtQuick.Layouts
import CyberHand
import CyberHand.Core

// TACTILE mode: PaXini DP-S2015 sensors behind the MainBoard (fw mbtest-0.5, `px ...`).
// Power on / zero / off, total force of the 6 sensors, the 52 taxels of one sensor (PXSR-like view), Fx/Fy/Fz chart.
Item {
    id: root
    readonly property var tac: Core.tactile
    readonly property var fingerKeys: ["", "T", "I", "M", "R", "P"]
    readonly property var fingerNames: ["—", "Cái (T)", "Trỏ (I)", "Giữa (M)", "Áp út (R)", "Út (P)"]
    readonly property var axisColors: ["#E06C75", "#61AFEF", "#E5C07B"]
    property int scaleMode: 0
    property bool showArrows: true
    property bool showIndex: false
    readonly property string sel: "S" + tac.selected
    readonly property bool ready: tac.state === "ready"

    property Component toolbar: Component {
        RowLayout {
            spacing: 6
            Led {
                on: root.tac.available && root.ready
                onColor: root.tac.powerFault ? Theme.liveRed : Theme.ledGreen
            }
            TextLabel {
                text: root.tac.stateText
                      + (root.tac.readyIn >= 0 ? qsTr(" · ready sau %1 s").arg(Math.ceil(root.tac.readyIn)) : "")
                      + (root.tac.powerFault ? qsTr(" · FAULT nguồn") : "")
                color: root.tac.powerFault ? Theme.liveRed : Theme.textPrimary
            }
            VSep {}
            FlatButton {
                text: qsTr("Bật")
                iconPath: Icons.power
                enabled: root.tac.available && root.tac.readyIn < 0 && !root.ready
                tip: qsTr("px on: CS = 111 giữ 1 s, cấp nguồn, ready sau khoảng 9 s")
                onClicked: root.tac.powerOn()
            }
            FlatButton {
                text: qsTr("Zero")
                iconPath: Icons.zero
                accent: root.tac.needZero
                enabled: root.tac.available && root.ready
                tip: qsTr("px zero: thả tay, không chạm vật. Bắt buộc sau mỗi lần bật nguồn")
                onClicked: root.tac.zero()
            }
            FlatButton {
                text: qsTr("Tắt")
                enabled: root.tac.available && root.tac.state !== "off" && root.tac.state !== ""
                tip: qsTr("px off: tắt nguồn cả 6 cảm biến (mất zero)")
                onClicked: root.tac.powerOff()
            }
            IconButton { iconPath: Icons.refresh; enabled: root.tac.available; tip: qsTr("px st: hỏi trạng thái"); onClicked: root.tac.query() }
            VSep {}
            TextLabel { text: qsTr("Stream"); secondary: true }
            NumberField {
                Layout.preferredWidth: 64
                value: root.tac.streamHz; decimals: 0; from: 0; to: 83; unit: "Hz"
                onCommitted: (v) => root.tac.streamHz = v
            }
            FlatCheck { text: qsTr("Hiện dòng PX"); checked: root.tac.showLines; onToggled: root.tac.showLines = checked }
            Item { Layout.fillWidth: true }
            TextLabel {
                visible: root.tac.available
                secondary: true
                color: root.tac.pxfLost > 0 ? Theme.warnAmber : Theme.textSecondary
                text: qsTr("PXF %1/s · mất %2").arg(Math.round(root.tac.pxfRate)).arg(root.tac.pxfLost)
                      + (root.tac.detail ? qsTr(" · điểm %1/s").arg(Math.round(root.tac.taxRate)) : "")
            }
        }
    }

    FileDialog {
        id: mapDialog
        title: qsTr("File bản đồ điểm DP-S2015")
        nameFilters: [qsTr("JSON (*.json)")]
        onAccepted: root.tac.loadMap(selectedFile)
    }

    component SensorCard: Rectangle {
        id: card
        required property var s
        readonly property bool selected: root.tac.selected === s.code
        readonly property bool live: s.ok
        implicitHeight: 70
        radius: Theme.radiusSmall
        color: selected ? Theme.bgHover : Theme.bgSunken
        border.width: selected ? 1 : 0
        border.color: Theme.accentGreen
        opacity: s.present || s.ok ? 1 : 0.55

        MouseArea { anchors.fill: parent; onClicked: root.tac.selected = card.s.code }

        ColumnLayout {
            anchors.fill: parent
            anchors.margins: 6
            spacing: 3
            RowLayout {
                spacing: 5
                Text {
                    text: "S" + card.s.code
                    color: Theme.textStrong
                    font.family: Theme.fontFamily
                    font.pixelSize: Theme.fontSize
                    font.bold: true
                }
                FlatCombo {
                    Layout.preferredWidth: 92
                    implicitHeight: 20
                    font.pixelSize: Theme.fontSmall
                    model: root.fingerNames
                    currentIndex: Math.max(0, root.fingerKeys.indexOf(card.s.finger))
                    onActivated: (i) => root.tac.setFinger(card.s.code, root.fingerKeys[i])
                }
                Item { Layout.fillWidth: true }
                Badge {
                    visible: card.live && !card.s.zeroed
                    text: qsTr("chưa zero")
                    fill: Theme.warnAmber
                }
                Badge {
                    visible: card.s.present && !card.live
                    text: qsTr("không đọc")
                    fill: Theme.liveRed
                }
                Badge {
                    visible: !card.s.present && !card.live && root.ready
                    text: qsTr("không có")
                    fill: Theme.textMuted
                }
            }
            Text {
                text: card.live ? qsTr("Fx %1  Fy %2  Fz %3 N").arg(card.s.fx.toFixed(1)).arg(card.s.fy.toFixed(1)).arg(card.s.fz.toFixed(1))
                                : "Fx —  Fy —  Fz —"
                color: card.live ? Theme.textPrimary : Theme.textMuted
                font.family: Theme.monoFamily
                font.pixelSize: Theme.fontSmall
            }
            Rectangle {
                Layout.fillWidth: true
                Layout.preferredHeight: 5
                radius: 2
                color: Theme.bgDeep
                Rectangle {
                    readonly property real t: card.live ? Math.min(1, card.s.fz / root.tac.tipMaxN) : 0
                    width: parent.width * t
                    height: parent.height
                    radius: 2
                    color: root.tac.colorAt(t)
                }
            }
        }
    }

    ColumnLayout {
        anchors.fill: parent
        anchors.margins: 8
        spacing: 6

        // what to do next
        Rectangle {
            Layout.fillWidth: true
            Layout.preferredHeight: 26
            visible: !root.tac.available || root.tac.needZero || root.tac.powerFault || root.tac.state === "off"
            radius: Theme.radiusSmall
            color: Theme.alpha(root.tac.powerFault ? Theme.liveRed : (root.tac.needZero ? Theme.warnAmber : Theme.infoBlue), 0.18)
            TextLabel {
                anchors.fill: parent
                anchors.leftMargin: 8
                verticalAlignment: Text.AlignVCenter
                elide: Text.ElideRight
                text: !root.tac.available
                      ? qsTr("Cần kết nối tới MainBoard: Kết nối 1 cổng (USB MainBoard), WiFi, hoặc CAN → MainBoard qua WiFi / USB.")
                      : root.tac.powerFault ? qsTr("TPS2553 báo quá dòng nguồn cảm biến. Kiểm cáp, rồi Tắt / Bật lại.")
                      : root.tac.needZero ? qsTr("Có cảm biến chưa zero: thả tay, không chạm vật, rồi bấm Zero.")
                      : qsTr("Cảm biến đang tắt: bấm Bật (ready sau khoảng 9 s).")
            }
        }

        RowLayout {
            Layout.fillWidth: true
            Layout.fillHeight: true
            spacing: 8

            // the 6 sensors
            ScrollView {
                Layout.preferredWidth: 400
                Layout.minimumWidth: 300
                Layout.fillHeight: true
                clip: true
                contentWidth: availableWidth
                GridLayout {
                    width: parent.width
                    columns: 2
                    columnSpacing: 6
                    rowSpacing: 6
                    Repeater {
                        model: root.tac.sensors
                        SensorCard {
                            required property var modelData
                            s: modelData
                            Layout.fillWidth: true
                        }
                    }
                    RowLayout {
                        Layout.columnSpan: 2
                        spacing: 6
                        TextLabel { text: qsTr("Màu đầu ngón 3D: đỏ ở"); secondary: true }
                        NumberField {
                            Layout.preferredWidth: 70
                            value: root.tac.tipMaxN; decimals: 1; from: 0.5; to: 25.5; unit: "N"
                            onCommitted: (v) => root.tac.tipMaxN = v
                        }
                    }
                }
            }

            // one sensor: 52 taxels
            Rectangle {
                Layout.fillWidth: true
                Layout.fillHeight: true
                Layout.minimumWidth: 240
                color: Theme.bgSunken
                radius: Theme.radiusSmall
                ColumnLayout {
                    anchors.fill: parent
                    anchors.margins: 6
                    spacing: 4
                    RowLayout {
                        spacing: 6
                        FlatCheck {
                            text: qsTr("Xem 52 điểm %1").arg(root.sel)
                            checked: root.tac.detail
                            enabled: root.tac.available && root.ready
                            onToggled: root.tac.detail = checked
                        }
                        NumberField {
                            Layout.preferredWidth: 64
                            value: root.tac.taxHz; decimals: 0; from: 1; to: 83; unit: "Hz"
                            onCommitted: (v) => root.tac.taxHz = v
                        }
                        FlatCheck { text: qsTr("Fx Fy"); checked: root.tac.xyz; onToggled: root.tac.xyz = checked }
                        Item { Layout.fillWidth: true }
                        IconButton { iconPath: Icons.folder; tip: qsTr("Chọn file bản đồ điểm (dữ liệu của hãng, không kèm trong app)"); onClicked: mapDialog.open() }
                    }
                    RowLayout {
                        spacing: 6
                        FlatCheck { text: qsTr("Mũi tên"); checked: root.showArrows; onToggled: root.showArrows = checked }
                        FlatCheck { text: qsTr("Số idx"); checked: root.showIndex; onToggled: root.showIndex = checked }
                        Item { Layout.fillWidth: true }
                        TextLabel { text: qsTr("Thang"); secondary: true }
                        SegmentToggle {
                            options: [qsTr("Theo khung"), qsTr("0–255")]
                            currentIndex: root.scaleMode
                            onActivated: (i) => root.scaleMode = i
                        }
                    }
                    TaxelView {
                        Layout.fillWidth: true
                        Layout.fillHeight: true
                        model: root.tac
                        scaleMode: root.scaleMode
                        showArrows: root.showArrows
                        showIndex: root.showIndex
                        backgroundColor: Theme.bgSunken
                        textColor: Theme.textPrimary
                    }
                    TextLabel {
                        Layout.fillWidth: true
                        text: root.tac.mapInfo
                        muted: true
                        elide: Text.ElideMiddle
                        font.pixelSize: Theme.fontTiny
                    }
                    TextLabel {
                        Layout.fillWidth: true
                        visible: root.tac.taxCode > 0 && root.tac.taxCode !== root.tac.selected
                        text: qsTr("Đang hiện S%1 (lệnh px tax gõ tay)").arg(root.tac.taxCode)
                        color: Theme.warnAmber
                        font.pixelSize: Theme.fontTiny
                    }
                }
            }

            // total force of the selected sensor over time
            ColumnLayout {
                Layout.preferredWidth: 340
                Layout.minimumWidth: 160
                Layout.fillHeight: true
                spacing: 2
                TextLabel { text: qsTr("%1: Fx, Fy, Fz (N)").arg(root.sel); secondary: true }
                PlotItem {
                    Layout.fillWidth: true
                    Layout.fillHeight: true
                    source: root.tac.series
                    followLatest: true
                    window: 10
                    onlyChannels: [root.sel + " Fx", root.sel + " Fy", root.sel + " Fz"]
                    autoY: true
                    colors: {
                        var c = []
                        var names = root.tac.series.channelNames
                        for (var i = 0; i < names.length; ++i)
                            c.push(root.axisColors[i % 3])
                        return c
                    }
                    backgroundColor: Theme.bgSunken
                    gridColor: Theme.grid
                    textColor: Theme.textPrimary
                    xLabel: qsTr("Time (s)")
                }
                RowLayout {
                    spacing: 10
                    Repeater {
                        model: ["Fx", "Fy", "Fz"]
                        RowLayout {
                            required property int index
                            required property string modelData
                            spacing: 4
                            Rectangle { width: 10; height: 3; color: root.axisColors[index] }
                            TextLabel { text: modelData; secondary: true; font.pixelSize: Theme.fontSmall }
                        }
                    }
                }
            }
        }
    }
}
