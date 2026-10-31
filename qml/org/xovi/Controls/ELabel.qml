import QtQuick
import ark.controls as ArkControls

ArkControls.Body {
    property bool emphasized: false
    color: "black"
    type: emphasized ? ArkControls.Body.MediumStrong : ArkControls.Body.Medium
    wrapMode: Text.Wrap
    verticalAlignment: Text.AlignVCenter
}
