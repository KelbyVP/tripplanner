pragma ComponentBehavior: Bound
import QtQuick
import QtQuick.Controls
import QtQuick.Layouts
import TripPlanner.Skin

Rectangle {
    id: routeMap
    property var legs: []
    readonly property int stopCount: stops.length
    readonly property var stops: {
        var res = [];
        if (!legs || legs.length === 0) return res;
        
        // Stop 0: origin
        var first = legs[0];
        res.push({
            code: first.departureAirport ? first.departureAirport : "DEP",
            city: first.departureCity ? first.departureCity : (first.departureAirport ? first.departureAirport : ""),
            time: first.departureTime ? first.departureTime : "",
            isLayover: false
        });

        // Intermediate stops
        for (var i = 0; i < legs.length - 1; ++i) {
            var curr = legs[i];
            res.push({
                code: curr.arrivalAirport ? curr.arrivalAirport : "STP",
                city: curr.arrivalCity ? curr.arrivalCity : (curr.arrivalAirport ? curr.arrivalAirport : ""),
                time: curr.arrivalTime ? curr.arrivalTime : "",
                isLayover: true
            });
        }

        // Final destination
        var last = legs[legs.length - 1];
        res.push({
            code: last.arrivalAirport ? last.arrivalAirport : "ARR",
            city: last.arrivalCity ? last.arrivalCity : (last.arrivalAirport ? last.arrivalAirport : ""),
            time: last.arrivalTime ? last.arrivalTime : "",
            isLayover: false
        });
        return res;
    }

    Layout.fillWidth: true
    implicitHeight: 112
    radius: 10
    color: Skin.kraft
    border.color: Skin.rule
    border.width: 1
    clip: true

    // Subtle cartoon clouds in corners
    Item {
        anchors.fill: parent
        opacity: 0.35

        // Left cloud
        Rectangle {
            x: 12; y: 10
            width: 28; height: 14
            radius: 7
            color: Skin.card
        }
        Rectangle {
            x: 20; y: 6
            width: 18; height: 18
            radius: 9
            color: Skin.card
        }

        // Right cloud
        Rectangle {
            anchors.right: parent.right
            anchors.rightMargin: 16
            y: 12
            width: 32; height: 15
            radius: 7.5
            color: Skin.card
        }
        Rectangle {
            anchors.right: parent.right
            anchors.rightMargin: 26
            y: 8
            width: 20; height: 20
            radius: 10
            color: Skin.card
        }
    }

    // Top subtle label
    Row {
        anchors.top: parent.top
        anchors.topMargin: 8
        anchors.horizontalCenter: parent.horizontalCenter
        spacing: 6

        Text {
            text: "✈"
            color: Skin.navy
            font.pixelSize: Theme.sp(11)
        }
        Text {
            text: legs.length > 1 ? (legs.length - 1) + " Connection Route" : "Non-stop Flight"
            color: Skin.muted
            font.family: Skin.fontSans
            font.pixelSize: Theme.sp(10)
            font.weight: Font.Medium
        }
    }

    // Flight Canvas for curved dotted flight paths
    Canvas {
        id: mapCanvas
        anchors.fill: parent
        onPaint: {
            var ctx = getContext("2d");
            ctx.clearRect(0, 0, width, height);
            if (routeMap.stopCount < 2) return;

            ctx.lineWidth = 2;
            ctx.strokeStyle = Skin.navy;
            ctx.setLineDash([4, 4]);

            var pinY = height - 42;
            var usableW = width - 64;
            var stepX = usableW / (routeMap.stopCount - 1);

            for (var i = 0; i < routeMap.stopCount - 1; ++i) {
                var x1 = 32 + i * stepX;
                var x2 = 32 + (i + 1) * stepX;
                var midX = (x1 + x2) / 2;
                var peakY = pinY - 32;

                ctx.beginPath();
                ctx.moveTo(x1, pinY);
                ctx.quadraticCurveTo(midX, peakY, x2, pinY);
                ctx.stroke();

                // Cute airplane at peak
                ctx.save();
                ctx.font = "12px sans-serif";
                ctx.fillStyle = Skin.navy;
                ctx.textAlign = "center";
                ctx.textBaseline = "middle";
                ctx.fillText("✈", midX, peakY - 2);
                ctx.restore();
            }
        }

        Connections {
            target: routeMap
            function onWidthChanged() { mapCanvas.requestPaint(); }
            function onStopsChanged() { mapCanvas.requestPaint(); }
        }
    }

    // City and Layover Pins
    Item {
        anchors.fill: parent

        Repeater {
            model: routeMap.stops
            delegate: Item {
                id: pinItem
                required property var modelData
                required property int index

                readonly property real pinX: {
                    if (routeMap.stopCount <= 1) return routeMap.width / 2;
                    var usableW = routeMap.width - 64;
                    var step = usableW / (routeMap.stopCount - 1);
                    return 32 + index * step;
                }

                x: pinX - width / 2
                y: routeMap.height - 56
                width: 70
                height: 52

                // Layover tag above intermediate pins
                Rectangle {
                    visible: pinItem.modelData.isLayover
                    anchors.bottom: pinCircle.top
                    anchors.bottomMargin: 3
                    anchors.horizontalCenter: parent.horizontalCenter
                    height: 14
                    width: layoverTxt.implicitWidth + 8
                    radius: 3
                    color: Skin.tabChoiceOff
                    border.color: Skin.rule
                    border.width: 1

                    Text {
                        id: layoverTxt
                        anchors.centerIn: parent
                        text: "Layover"
                        color: Skin.tabChoiceOffText
                        font.family: Skin.fontSans
                        font.pixelSize: Theme.sp(8)
                        font.weight: Font.DemiBold
                    }
                }

                // Pin circle badge
                Rectangle {
                    id: pinCircle
                    anchors.horizontalCenter: parent.horizontalCenter
                    y: 10
                    width: 16
                    height: 16
                    radius: 8
                    color: pinItem.index === routeMap.stopCount - 1 ? Skin.routePinFinal : Skin.routePinWay
                    border.color: Skin.navy
                    border.width: 1.5

                    // Inner dot
                    Rectangle {
                        anchors.centerIn: parent
                        width: 6
                        height: 6
                        radius: 3
                        color: pinItem.index === routeMap.stopCount - 1 ? Skin.routePinFinalDot : Skin.routePinWayDot
                    }
                }

                // Airport Code
                Text {
                    id: codeText
                    anchors.top: pinCircle.bottom
                    anchors.topMargin: 2
                    anchors.horizontalCenter: parent.horizontalCenter
                    text: pinItem.modelData.code
                    color: Skin.ink
                    font.family: Skin.fontSans
                    font.pixelSize: Theme.sp(10)
                    font.weight: Font.Bold
                }

                // Time or city
                Text {
                    anchors.top: codeText.bottom
                    anchors.topMargin: -1
                    anchors.horizontalCenter: parent.horizontalCenter
                    text: pinItem.modelData.time ? pinItem.modelData.time : pinItem.modelData.city
                    color: Skin.muted
                    font.family: Skin.fontSans
                    font.pixelSize: Theme.sp(8)
                    elide: Text.ElideRight
                    width: parent.width
                    horizontalAlignment: Text.AlignHCenter
                }
            }
        }
    }
}
