pragma Singleton
import QtQuick
import ark.tokens as ArkTokens

QtObject {
    // Read the host's semantic roles, including its accessibility selection.
    // Never copy font sizes or mutate xochitl's global tokens.
    readonly property var tokens: ArkTokens.Settings.accessibility ? (ArkTokens.Style.a11y ?? ArkTokens.Style) : ArkTokens.Style
    readonly property var normal: tokens.body.md
    readonly property var strong: tokens.body.md_strong
    readonly property var caption: tokens.caption.md
    readonly property int pixelSize: normal.fontSize
    readonly property int weight: normal.fontWeight
    readonly property string family: normal.fontFamily
}
