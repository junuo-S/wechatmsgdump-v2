import QtQuick
import QtQuick.Effects
import "../theme"

// White rounded card with a two-layer drop shadow: wide low-alpha ambient
// lift + tight key shadow. Each layer is a dedicated RectangularShadow sibling
// (a cheap shader rectangle), not a layer effect on the content, so card
// children render normally and stay inexpensive. Declared children are
// reparented into the card body via the default alias.
Item {
    id: card
    default property alias content: body.data
    property alias radius: body.radius
    property alias color: body.color

    RectangularShadow {
        anchors.fill: body
        radius: body.radius
        blur: 16
        spread: 0
        offset.y: 4
        color: Theme.shadowCardAmbient
    }

    RectangularShadow {
        anchors.fill: body
        radius: body.radius
        blur: 6
        spread: 0
        offset.y: 1
        color: Theme.shadowCardKey
    }

    Rectangle {
        id: body
        anchors.fill: parent
        radius: Theme.radiusCard
        color: Theme.cardBackground
        border.color: Theme.windowBorder
        border.width: 1
    }
}
