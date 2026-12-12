import QtQuick
import QtQuick.Layouts
import Mixxx 1.0 as Mixxx

// Groove Station: the sequencer and synth of Mixxx's Groove panel, with the
// FX Station over its sound, as an app of its own.
Window {
    id: window

    // Each panel can be hidden; at least one is always shown
    property bool showGroove: true
    property bool showFx: true

    // With little height both panels don't fit: one at a time
    readonly property bool compact: height < 560
    onCompactChanged: {
        if (compact && showGroove && showFx) {
            showFx = false;
        }
    }

    color: "#0b0e13"
    height: 720
    title: "Groove Station"
    visibility: Window.FullScreen
    width: 1280

    Mixxx.ControlProxy {
        id: bpmControl

        group: "[FxStation]"
        key: "bpm"
    }

    // A button of the top bar: lit when active
    component BarButton: Rectangle {
        id: barButton

        property bool active: false
        property color activeColor: "#00e5ff"
        property string text: ""
        signal clicked

        border.color: active ? activeColor : "#323a48"
        border.width: active ? 2 : 1
        color: barTap.pressed ? "#2a3240" : (active ? Qt.darker(activeColor, 2.6) : "#161b24")
        radius: 4

        Text {
            anchors.centerIn: parent
            color: barButton.active ? "#ffffff" : "#b0bec5"
            font.bold: true
            font.pixelSize: 14
            text: barButton.text
        }
        TapHandler {
            id: barTap

            gesturePolicy: TapHandler.ReleaseWithinBounds
            longPressThreshold: 3600

            onTapped: barButton.clicked()
        }
    }

    ColumnLayout {
        anchors.fill: parent
        anchors.margins: 4
        spacing: 4

        // ---- Top bar ----
        Rectangle {
            Layout.fillWidth: true
            Layout.preferredHeight: 46
            color: "#12161d"
            radius: 6

            RowLayout {
                anchors.fill: parent
                anchors.margins: 5
                spacing: 8

                Text {
                    color: "#b2ff59"
                    font.bold: true
                    font.letterSpacing: 2
                    font.pixelSize: 16
                    text: "GROOVE STATION"
                }
                BarButton {
                    Layout.fillHeight: true
                    Layout.preferredWidth: 96
                    active: window.showGroove
                    activeColor: "#76ff03"
                    text: "GROOVE"
                    onClicked: {
                        if (window.compact) {
                            window.showGroove = true;
                            window.showFx = false;
                            return;
                        }
                        window.showGroove = !window.showGroove;
                        if (!window.showGroove && !window.showFx) {
                            window.showFx = true;
                        }
                    }
                }
                BarButton {
                    Layout.fillHeight: true
                    Layout.preferredWidth: 96
                    active: window.showFx
                    text: "FX ST"
                    onClicked: {
                        if (window.compact) {
                            window.showFx = true;
                            window.showGroove = false;
                            return;
                        }
                        window.showFx = !window.showFx;
                        if (!window.showGroove && !window.showFx) {
                            window.showGroove = true;
                        }
                    }
                }
                Item {
                    Layout.fillWidth: true
                }
                Text {
                    color: "#90a4ae"
                    font.bold: true
                    font.pixelSize: 12
                    text: "BPM"
                }
                BarButton {
                    Layout.fillHeight: true
                    Layout.preferredWidth: 44
                    text: "−"
                    onClicked: bpmControl.value = Math.round(bpmControl.value) - 1
                }
                Text {
                    Layout.preferredWidth: 64
                    color: "#ffffff"
                    font.bold: true
                    font.pixelSize: 22
                    horizontalAlignment: Text.AlignHCenter
                    text: Number(bpmControl.value).toFixed(1)
                }
                BarButton {
                    Layout.fillHeight: true
                    Layout.preferredWidth: 44
                    text: "+"
                    onClicked: bpmControl.value = Math.round(bpmControl.value) + 1
                }
            }
        }

        // ---- Groove Station: sequencer, finger drums and synth keys ----
        GrooveStation {
            Layout.fillHeight: true
            Layout.fillWidth: true
            visible: window.showGroove

            onCloseRequested: {
                window.showGroove = false;
                window.showFx = true;
            }
        }

        // ---- FX Station: a strip under Groove, or the whole window alone ----
        FxStation {
            Layout.fillHeight: !window.showGroove
            Layout.fillWidth: true
            Layout.preferredHeight: window.showGroove ? Math.min(280, window.height * 0.4) : -1
            visible: window.showFx

            onCloseRequested: {
                window.showFx = false;
                window.showGroove = true;
            }
        }
    }
}
