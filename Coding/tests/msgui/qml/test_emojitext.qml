import QtQuick
import QtTest
import "../../../msgui/resource/qml/components"
import "../../../msgui/resource/qml/theme"
import "../../../msgui/resource/qml/js/emoji.js" as EmojiHtml

TestCase {
    id: testCase
    name: "EmojiText"
    when: windowShown
    width: 640
    height: 480
    visible: true

    Component {
        id: editorComponent
        EmojiTextEdit {
            width: 420
            textPixelSize: 14
            emojiPixelSize: 20
        }
    }

    Component {
        id: quoteComponent
        EmojiRichText {
            width: 300
            emojiPixelSize: 17
        }
    }

    Component {
        id: elidedComponent
        EmojiElidedText {
            width: 120
            emojiPixelSize: 14
        }
    }

    Component {
        id: bubbleComponent
        MessageBubble {
            width: 420
            maxBubbleWidth: 420
        }
    }

    function sampleSegments() {
        return [
            { kind: "text", text: "A" },
            { kind: "emoji", id: "wechat.classic.001", asset: "qrc:/emoji/wechat/classic/001.png", text: "[微笑]" },
            { kind: "text", text: "\r\n" },
            { kind: "emoji", id: "wechat.modern.2013", asset: "qrc:/emoji/wechat/modern/2013.png", text: "[Blush]" },
            { kind: "text", text: "Z" }
        ]
    }

    function test_richTextEscapesTextAndEmbedsOriginalAssets() {
        var html = EmojiHtml.richText([
            { kind: "text", text: 'a<&"\r\n b' },
            { kind: "emoji", id: "wechat.classic.001", asset: "qrc:/emoji/wechat/classic/001.png", text: "[微笑]" }
        ], 20)
        verify(html.indexOf("a&lt;&amp;&quot;<br/> b") >= 0)
        verify(html.indexOf('<img src="qrc:/emoji/wechat/classic/001.png" width="20" height="20"') >= 0)
        verify(html.indexOf('align="top"') >= 0)
        compare(EmojiHtml.richText([], 20), "")
    }

    function test_styledTextEscapesTextWithoutUnsupportedSpan() {
        var html = EmojiHtml.styledText([
            { kind: "text", text: 'a<&"\n b\tc' },
            { kind: "emoji", id: "wechat.classic.001", asset: "qrc:/emoji/wechat/classic/001.png", text: "[微笑]" }
        ], 14)
        compare(html.indexOf("<span"), -1)
        verify(html.indexOf("a&lt;&amp;&quot;<br/>&nbsp;b&nbsp;&nbsp;&nbsp;&nbsp;c") >= 0)
        verify(html.indexOf('<img src="qrc:/emoji/wechat/classic/001.png" width="14" height="14"') >= 0)
        compare(EmojiHtml.styledText([], 14), "")
    }

    function test_emojiSegmentKeepsCatalogIdentityForEmoji() {
        var emoji = EmojiHtml.emojiSegment({
            label: "[微笑]",
            count: 3,
            emojiId: "wechat.classic.001",
            emojiAsset: "qrc:/emoji/wechat/classic/001.png"
        })
        compare(emoji.kind, "emoji")
        compare(emoji.text, "[微笑]")
        compare(emoji.id, "wechat.classic.001")
        compare(emoji.asset, "qrc:/emoji/wechat/classic/001.png")

        var plain = EmojiHtml.emojiSegment({ label: "hello", count: 3 })
        compare(plain.kind, "text")
        compare(plain.text, "hello")
        compare(EmojiHtml.emojiSegment(null).text, "")
    }

    function test_displayNameRemovesAliasBrackets() {
        compare(EmojiHtml.displayName("[微笑]"), "微笑")
        compare(EmojiHtml.displayName("hello"), "hello")
        compare(EmojiHtml.displayName(""), "")
        compare(EmojiHtml.displayName(null), "")
    }

    function test_elidedPreviewRendersEmojiWithElisionSupport() {
        var preview = createTemporaryObject(elidedComponent, testCase, {
            segments: [
                { kind: "text", text: "A" },
                { kind: "emoji", id: "wechat.classic.001", asset: "qrc:/emoji/wechat/classic/001.png", text: "[微笑]" },
                { kind: "text", text: " a longer preview which must be truncated" }
            ],
            fallbackText: "fallback"
        })
        verify(preview !== null)
        compare(preview.textFormat, Text.StyledText)
        compare(preview.elide, Text.ElideRight)
        compare(preview.maximumLineCount, 1)
        compare(preview.lineCount, 1)
        verify(preview.text.indexOf('<img src="qrc:/emoji/wechat/classic/001.png" width="14" height="14"') >= 0)
        verify(preview.implicitWidth > preview.width)
        verify(preview.truncated)
        waitForRendering(preview)
        wait(50)
        var image = grabImage(preview)
        var colored = 0
        for (var y = 0; y < image.height; ++y) {
            for (var x = 0; x < image.width; ++x) {
                var color = image.pixel(x, y)
                if (Math.abs(color.r - color.b) > 0.05 || Math.abs(color.g - color.b) > 0.05)
                    ++colored
            }
        }
        verify(colored > 20)
    }

    function test_displayOffsetsAndRawSelectionMapping() {
        var segments = sampleSegments()
        var raw = "A[微笑]\r\n[Blush]Z"
        compare(EmojiHtml.displayLength(segments), 5)
        compare(EmojiHtml.selectedRaw(segments, 0, 5), raw)
        compare(EmojiHtml.selectedRaw(segments, 1, 2), "[微笑]")
        compare(EmojiHtml.selectedRaw(segments, 2, 4), "\r\n[Blush]")
        compare(EmojiHtml.selectedRaw(segments, 0, 2), "A[微笑]")
        compare(EmojiHtml.selectedRaw(segments, 4, 5), "Z")
        compare(EmojiHtml.selectedRaw(segments, 3, 3), "")
    }

    function test_editorRendersAndCopiesOriginalRawText() {
        var raw = "A[微笑]\r\n[Blush]Z"
        var editor = createTemporaryObject(editorComponent, testCase, { segments: sampleSegments() })
        verify(editor !== null)
        verify(editor.naturalWidth > 0)
        verify(editor.contentHeight > 0)
        editor.selectRange(1, 2)
        compare(editor.selectedRawText, "[微笑]")
        editor.selectRange(2, 4)
        compare(editor.selectedRawText, "\r\n[Blush]")
        editor.selectRange(0, 5)
        compare(editor.selectedRawText, raw)
        editor.selectAll()
        verify(editor.hasSelection)
        compare(editor.selectedRawText, raw)
        verify(editor.copySelection())
    }

    function test_quoteRendersEmojiWithItsOwnPixelSize() {
        var quote = createTemporaryObject(quoteComponent, testCase, { segments: sampleSegments() })
        verify(quote !== null)
        verify(quote.implicitWidth > 0)
        verify(quote.contentHeight > 0)
        verify(quote.text.indexOf('width="17" height="17"') >= 0)
    }

    function test_emojiAssetDrawsColoredPixels() {
        var quote = createTemporaryObject(quoteComponent, testCase, {
            width: 32,
            height: 32,
            segments: [
                { kind: "emoji", id: "wechat.classic.001", asset: "qrc:/emoji/wechat/classic/001.png", text: "[微笑]" }
            ]
        })
        verify(quote !== null)
        waitForRendering(quote)
        wait(50)
        var image = grabImage(testCase)
        verify(image.width > 0)
        verify(image.height > 0)
        var colored = 0
        for (var y = 0; y < image.height; ++y) {
            for (var x = 0; x < image.width; ++x) {
                var color = image.pixel(x, y)
                if (Math.abs(color.r - color.b) > 0.05 || Math.abs(color.g - color.b) > 0.05)
                    ++colored
            }
        }
        verify(colored > 20)
    }

    function test_messageBubbleUsesSegmentedBodyAndQuoteOnlyForTypeOne() {
        var message = {
            type: 1,
            isSelf: false,
            senderUserName: "wxid_fixture",
            senderName: "Fixture",
            timeText: "12:00",
            content: {
                text: "A[微笑]\r\n[Blush]Z",
                textSegments: sampleSegments(),
                quoteText: "[爱心]",
                description: "",
                quoteSegments: [
                    { kind: "emoji", id: "wechat.classic.067", asset: "qrc:/emoji/wechat/classic/067.png", text: "[爱心]" }
                ]
            }
        }
        var bubble = createTemporaryObject(bubbleComponent, testCase, { message: message })
        verify(bubble !== null)
        compare(bubble.bodySegments().length, 5)
        compare(bubble.bodySegments()[1].kind, "emoji")
        compare(bubble.quoteSegments().length, 1)
        compare(bubble.quoteSegments()[0].kind, "emoji")
        verify(bubble.contentWidth > 0)
        verify(bubble.implicitHeight > 0)
        compare(bubble.messageTextForCopy(), message.content.text + "\n「[爱心]」")

        var fileMessage = {
            type: 49,
            isSelf: false,
            senderUserName: "wxid_fixture",
            content: { text: "[微笑]", title: "not rendered as an emoji" }
        }
        bubble.message = fileMessage
        compare(bubble.bodySegments().length, 1)
        compare(bubble.bodySegments()[0].kind, "text")
    }
}
