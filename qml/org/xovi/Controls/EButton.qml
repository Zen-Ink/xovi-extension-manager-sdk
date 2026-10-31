import QtQuick
import ark.controls as ArkControls
import ark.tokens as ArkTokens

ArkControls.Button {
    id: root
    property string iconName: ""
    property string iconBase: "qrc:/xovi/controls/icons/"
    readonly property color contentColor: !enabled ? "#808080" : checked ? "white" : "black"
    iconSource: iconName ? iconBase + iconName + ".svg" : ""
    type: ArkTokens.Button.secondary
    // Native Button owns its label role, icon size, padding and interaction states.
    // Device Qt is built without Accessibility attached properties.
    property string description: text || iconName
}
