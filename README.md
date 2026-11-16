# Xovi Extension Manager SDK

Optional C API headers, QML controls and translation helpers for extension
settings, navigation, session notifications and managed Unix Socket services. This is a build-time toolkit,
not an additional runtime plugin.

## Choose an integration path

**The SDK is optional.** A native plugin can use the QML/QMD path too; being a
native plugin does not require using the native settings API. Neither path below
requires a manifest or a JSON form schema. Keep your existing settings page,
backend, storage and translation catalogs.

| | QML API, optionally injected by QMD | Native provider API |
|---|---|---|
| Best fit | Reuse an existing QML page or QMD | Discover settings independently of a QML object's lifetime |
| SDK dependency | None | Use the small C ABI header; shared controls/i18n helpers are optional |
| Page and PIN support | `registerPage()`; `openPage()` alone does not create a PIN entry | Export a settings provider; optional presentation/default PIN metadata |
| Discovery | After registration code runs; its owner must stay alive | From an initialized native plugin's XOVI exports |
| Main tradeoff | Any added firmware QMD injection point needs version maintenance | Requires native compilation and compliance with the ABI/lifetime rules |
| Background work | Needs an available QML bridge to call UI services | Optional notification/navigation APIs can be called from native code without creating a settings page |

Native registration avoids adding a per-plugin firmware injection just for the
entry. Manager UI itself still needs firmware compatibility. Both paths load the
page on demand: registration/discovery does **not** prove the QML can render.
The host reports page creation errors, but cannot prevent arbitrary synchronous
plugin code from blocking the GUI thread.

## Minimal examples

- **No SDK:** [QML/QMD integration](https://github.com/Zen-Ink/xovi-extension-manager-ui/blob/master/docs/integration.md#1-qmlqmd-no-sdk) — open an existing page, or register it for the list and PINs.
- **Native:** [Native provider integration](docs/native-integration.md) — export a small descriptor from your existing plugin.

## Optional pieces

Use only what your plugin needs:

- `xovi-settings.h`: native settings provider descriptors.
- `xovi-navigation.h`: optional native API for opening another plugin's settings.
- `xovi-notifications.h`: [notification events and state queries](docs/notification-events.md), ABI 3 (breaking change).
- `xovi-sockets.h`: [managed Unix Socket services](docs/managed-sockets.md), ABI 1; external clients need no SDK.
- `xovi-usb.h`: optional Qt-thread read-only UDC observer; the caller supplies actual UDC state and charger-online paths. UDC events and kernel power-supply events resample both inputs. `configured` with online charger reports connected, `not attached` with offline charger reports disconnected, other states or read errors report unknown. This does not control USB or prove an event source works on an unverified device.
- `qrr-api.h`: qt-resource-rebuilder injection feedback; not proof of successful QML rendering.
- `nfj-capabilities.h`: uncached presence checks for the separate service-login and NFJ-sync markers. These control optional UI injection, never API authorization.
- `xovi_controls.qrc`: shared QML controls; embed only if your page imports them.
- `i18n.pri` / `xovi-i18n.h`: optional translation helpers. Catalogs belong to each plugin.

For optional controls, add `RESOURCES += $$PWD/sdk/xovi_controls.qrc` to qmake.
For translation helpers, set `XOVI_TRANSLATION_ID` and `XOVI_TRANSLATION_DIR`
before `include($$PWD/sdk/i18n.pri)`. Neither is needed for the native example.
Embedded controls remain available when manager-ui is disabled.

## Tests

`tests/run-i18n-tests.sh` runs Qt 6 host tests using checked-in fixtures.
Catalog checks are workspace integration tests; set `XOVI_WORKSPACE` to the
rm-xovi-extensions checkout.

## Live language changes

The shared language service uses only the in-process `xoviNativeUiLanguage`
value. Manager-ui observes successful installation of xochitl's native
`reMarkable_*.qm` translator and reads `QTranslator::language()` from that
already-loaded object. Plugin translators are ignored by this observer.
No language settings files, file watchers, environment locale or new QML
engine defaults select the session language.

Before native language is observed, `currentLanguage()` is empty and the
application property `xoviUiLanguageReady` is false. This is an unsynchronized
state; source strings remain visible until the native value arrives. On the
first value and subsequent changes, catalogs reload and attached engines
retranslate. English catalogs remain the translation fallback for unsupported
native languages, not a guess about the native selection.

Plugins retain their own catalogs. The helper's old V2 watcher/list fields are
reserved for cross-DSO layout compatibility and are never populated or used.
Rebuild SDK consumers together to remove old file-reading implementations;
manager-ui must also be updated to supply the native runtime value. Without a
runtime observer, the SDK stays unsynchronized rather than guessing a locale.

## Native typography and the shared source

Maintain controls only in this SDK repository (`rm-xovi-extensions/sdk` in the
workspace). Each consumer's `sdk/` is a Git submodule, not a generated copy or
a symlink. Consumers with the existing `XOVI_SDK` qmake variable can build against
this checkout without modifying their own SDK submodule or unrelated dirty files:

```sh
XOVI_SDK=/absolute/path/to/rm-xovi-extensions/sdk qmake /path/to/plugin.pro
```

Both includes and `RESOURCES` must use that same `XOVI_SDK`; Advanced already
does so. For reproducible standalone builds, the consumer owner can fetch the
SDK commit and advance its gitlink after preserving/reconciling any local SDK
changes. Do not force-reset a dirty submodule or copy individual controls into it.
Build scripts must not rewrite the SDK. Existing binaries embed their old RCC;
source changes take effect when consumers are rebuilt and the GUI restarted.
Consumers embedded in the same process must use the same SDK revision because
they register the same `/qt/qml/org/xovi/Controls` resource URLs.

`qml/org/xovi/Controls/Typography.qml` reads the running host's
`ArkTokens.Style` (or `Style.a11y` when `ArkTokens.Settings.accessibility` is on).
`normal`, `strong`, and `caption` map to `body.md`, `body.md_strong`, and
`caption.md`. Existing `pixelSize`, `weight`, and `family` are derived aliases,
not another sizing scheme. `SettingsBody`, `SettingsLabel`, `SettingsTitle`,
`SettingsPanel`, `SettingsSidebarItem` and `EButton` retain native component
roles, spacing and state rendering. Choose the native `type`/`buttonSize` role;
do not override each page's font family, pixel size or global Ark tokens.

For a semantic emphasis such as an unread notification title, use:

```qml
ELabel { text: qsTr("Import completed"); emphasized: !notification.read }
```

`ELabel` is a native Body with Medium/MediumStrong roles. Native titles retain
their own font family and size; they are not enlarged body text. Layouts use
`ArkControls.Values.platform.padding/spacing` and orientation-aware `Values.margin`.
Font files provide glyphs, not the host QML context or theme. Keep the host's
QQmlEngine/creation context when opening a page. No document/reading/wallpaper
font preferences are changed by these controls.

## NFJ startup markers

The launcher supplies absolute file paths in `NFJ_SERVICE_LOGIN_MARKER` and
`NFJ_SYNC_MARKER`. Missing/unconfigured/non-file paths return false. Core's
service-session owner creates/removes the first after login/logout or invalidation;
The actual sync-route apply owner independently maintains the second; Cloud UI
only consumes it. Files need
no contents and must not contain tokens. A service login does not select NFJ sync.

Call `NfjCapabilities::serviceLoginPresent()` (or `nfjSyncPresent()` for an
NFJ-sync-specific feature) in `_xovi_construct` before registering its QRR patch.
Skip registration entirely when absent. Keep login/management surfaces available.
The reader never caches; the applied QMD and instantiated QML are process state.
Changing the marker does not undo them. Existing session notifications can withdraw
runtime contributions and stop work immediately; adding/removing a startup patch
requires the normal coordinated GUI restart. A QMD-policy `injectionsSet` also
only affects the next start; neither mechanism clears the shared QML cache.

The marker is not an entitlement, identity, token or permission check. Actual
operations still use the existing authenticated APIs. Gating QMD registration
does not unload the already loaded native library; to prevent native loading too,
use Manager's normal per-package disable path before the next start.
