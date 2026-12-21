import QtQuick
import "../js/emoji.js" as EmojiHtml

// Non-selectable rich text used by quoted-message previews.
Text {
    id: root
    property var segments: []
    property int emojiPixelSize: 17
    property string fallbackText: ""
    readonly property var effectiveSegments: segments && segments.length > 0
                                             ? segments
                                             : (fallbackText.length > 0 ? [EmojiHtml.plainSegment(fallbackText)] : [])
    textFormat: Text.RichText
    text: EmojiHtml.richText(effectiveSegments, emojiPixelSize)
}
