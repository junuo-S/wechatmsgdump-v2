import QtQuick
import "../js/emoji.js" as EmojiHtml
import "../theme"

// Selectable rich-text view for message text.  The underlying QTextDocument
// contains U+FFFC for each inline picture; all public copy helpers translate
// that display range back to the untouched raw alias spelling.
Item {
    id: root
    property var segments: []
    property int emojiPixelSize: 20
    property int textPixelSize: 14
    property bool italic: false
    property color textColor: "#000000"
    property string fallbackText: ""
    readonly property var effectiveSegments: {
        if (segments && segments.length > 0)
            return segments
        return fallbackText.length > 0 ? [EmojiHtml.plainSegment(fallbackText)] : []
    }
    readonly property string richHtml: EmojiHtml.richText(effectiveSegments, emojiPixelSize)
    readonly property real naturalWidth: measure.contentWidth
    readonly property real contentHeight: edit.contentHeight
    readonly property bool hasSelection: edit.selectionStart < edit.selectionEnd
    readonly property var selectedRawText: EmojiHtml.selectedRaw(
                                                effectiveSegments, edit.selectionStart, edit.selectionEnd)

    function selectAll() {
        edit.selectAll()
    }

    function selectRange(start, end) {
        edit.select(start, end)
    }

    function copySelection() {
        var value = selectedRawText
        if (value.length === 0)
            return false
        clipboard.text = value
        clipboard.selectAll()
        clipboard.copy()
        return true
    }

    implicitWidth: naturalWidth
    implicitHeight: edit.text.length > 0 ? contentHeight : 0

    Text {
        id: measure
        visible: false
        textFormat: Text.RichText
        text: root.richHtml
        font.pixelSize: root.textPixelSize
        font.italic: root.italic
        wrapMode: Text.NoWrap
    }

    TextEdit {
        id: edit
        width: root.width
        height: edit.length > 0 ? contentHeight : 0
        text: root.richHtml
        textFormat: TextEdit.RichText
        color: root.textColor
        font.pixelSize: root.textPixelSize
        font.italic: root.italic
        wrapMode: TextEdit.Wrap
        visible: edit.length > 0
        readOnly: true
        selectByMouse: true
        persistentSelection: true
        activeFocusOnPress: true
        cursorVisible: false
        selectionColor: Theme.accent
        selectedTextColor: Theme.textOnAccent
        leftPadding: 0
        rightPadding: 0
        topPadding: 0
        bottomPadding: 0

        Keys.onPressed: function(event) {
            if (event.matches(StandardKey.Copy)) {
                if (root.copySelection())
                    event.accepted = true
            }
        }
    }

    TextEdit {
        id: clipboard
        visible: false
    }
}
