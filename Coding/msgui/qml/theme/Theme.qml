pragma Singleton
import QtQuick

// WeChat-style design tokens. Single source of truth for palette, metrics and
// typography so every page and component stays visually consistent.
// Palette sampled from the reference WeChat 4.2 screenshot (see build-debug/ui-ref).
QtObject {
    // Surfaces
    readonly property color windowBackground: "#E0E0E0"
    readonly property color railBackground: "#E0E0E0"
    readonly property color listBackground: "#EEEEF0"
    readonly property color chatBackground: "#F5F5F5"
    readonly property color panelBackground: "#F5F5F5"
    readonly property color pageBackground: "#EEEEF0"
    readonly property color cardBackground: "#FFFFFF"
    readonly property color composerBackground: "#FFFFFF"
    readonly property color searchFieldBackground: "#FAFAFA"
    readonly property color hoverOverlay: "#E0E0E0"
    readonly property color divider: "#E0E0E0"
    readonly property color inputBorder: "#DDDDDD"
    readonly property color disabledBackground: "#EDEDED"

    // Accent / selection
    readonly property color accent: "#07C160"
    readonly property color accentHover: "#06AD56"
    readonly property color accentPressed: "#059A4C"
    readonly property color rowSelected: "#15AC70"
    readonly property color railActive: "#00C375"
    readonly property color danger: "#FA5151"

    // Bubbles
    readonly property color bubbleSelf: "#95EC69"
    readonly property color bubbleOther: "#FFFFFF"
    readonly property color bubblePlaceholder: "#FFFFFF"
    readonly property color quoteSelf: "#85E063"
    readonly property color quoteOther: "#F0F0F0"

    // Text
    readonly property color textPrimary: "#19191A"
    readonly property color textRegular: "#19191A"
    readonly property color textSecondary: "#9F9FA6"
    readonly property color textTertiary: "#B2B2B2"
    readonly property color disabledText: "#A5A5A5"
    readonly property color textOnAccent: "#FFFFFF"
    readonly property color textOnSelected: "#FFFFFF"

    // Icons
    readonly property color iconRegular: "#4C4C4C"
    readonly property color iconRail: "#656565"
    readonly property color iconMuted: "#AEAEAE"

    // Metrics
    readonly property int railWidth: 64
    readonly property int listWidth: 300
    readonly property int detailsWidth: 288
    readonly property int titleBarHeight: 40
    readonly property int headerHeight: 60
    readonly property int radiusSmall: 4
    readonly property int radiusMedium: 8
    readonly property int radiusBubble: 8
    readonly property int radiusButton: 8
    readonly property int avatarRadius: 4
    readonly property color hoverOverlayRail: "#D4D4D4"

    // Window chrome / cards
    readonly property int radiusCard: 12
    readonly property int radiusWindow: 8
    readonly property int windowMargin: 24
    readonly property color hairline: "#F0F0F0"
    // Layered shadows: a wide low-alpha ambient lift plus a tight key shadow
    // (and a contact layer for the window). Blur radii + offsets stay within
    // windowMargin so the falloff is never hard-clipped at the window edge.
    readonly property color shadowCardAmbient: "#14000000"
    readonly property color shadowCardKey: "#12000000"
    readonly property color shadowWindowAmbient: "#1F000000"
    readonly property color shadowWindowKey: "#24000000"
    readonly property color shadowWindowContact: "#14000000"
    readonly property color windowBorder: "#14000000"

    // Typography
    readonly property int fontTiny: 10
    readonly property int fontSmall: 11
    readonly property int fontNormal: 13
    readonly property int fontBody: 14
    readonly property int fontTitle: 15
    readonly property int fontHeadline: 20
}
