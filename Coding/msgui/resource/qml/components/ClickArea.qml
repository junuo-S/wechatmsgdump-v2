import QtQuick
import "../theme"

// MouseArea with an accessible button role, keyboard activation and a visible
// focus ring. Non-action surfaces (drag regions, hover tooltips) opt out with
// keyboardFocusable: false and accessibleRole: Accessible.NoRole.
MouseArea {
    id: control
    property string accessibleName: ""
    property string accessibleDescription: ""
    property int accessibleRole: Accessible.Button
    property bool keyboardFocusable: true
    property color focusRingColor: Theme.accent
    property bool accessibleCheckable: false
    property bool accessibleChecked: false
    property bool accessibleSelectable: false
    property bool accessibleSelected: false

    activeFocusOnTab: enabled && visible && keyboardFocusable
    Accessible.role: keyboardFocusable ? accessibleRole : Accessible.NoRole
    Accessible.name: keyboardFocusable ? accessibleName : ""
    Accessible.description: keyboardFocusable ? accessibleDescription : ""
    Accessible.checkable: keyboardFocusable && accessibleCheckable
    Accessible.checked: accessibleChecked
    Accessible.selectable: keyboardFocusable && accessibleSelectable
    Accessible.selected: accessibleSelected
    Accessible.onPressAction: {
        if (control.enabled)
            control.activateFromKeyboard()
    }

    function activateFromKeyboard() {
        control.clicked(null)
    }

    Keys.onPressed: function(event) {
        if (!control.enabled || !control.keyboardFocusable || event.isAutoRepeat)
            return
        if (event.key === Qt.Key_Return || event.key === Qt.Key_Enter || event.key === Qt.Key_Space) {
            control.activateFromKeyboard()
            event.accepted = true
        }
    }

    Rectangle {
        anchors.fill: parent
        anchors.margins: 1
        visible: control.activeFocus && control.keyboardFocusable
        color: "transparent"
        border.width: 2
        border.color: control.focusRingColor
        radius: Theme.radiusSmall
        z: 100
    }
}
