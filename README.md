# store module

The neutral storefront interface. `modules/store` talks to no storefront: it
declares six services (`store_service.h`) and the neutral `host.store_*` Luau
surface (`store_scripting.cpp`), which forwards to whichever backend
registered them. Each storefront is a backend module, `modules/store_<name>`,
that links `store`, so enabling a backend needs `store` too. This module
never names a concrete store.

At most one backend is active: `order_modules()` rejects two modules that
provide the same service, so enabling two backends fails at startup
(`service '...' is exported by both ...`).

## The six services

A backend registers each with `ModuleContext::service_registrar().provide()`
(version 1.0.0); a consumer reads it with `ModuleContext::services().find<T>(id)`.

| id | interface | provides |
|---|---|---|
| `store.core` | `StoreCore` | `is_owned(dlc_id = {})` (base app, or one DLC), `owned_dlc_ids()`, `store_name()`. Every backend provides it |
| `store.iap` | `StoreIap` | `products()` (`StoreProduct`: `id`, `title`, `price_display`), `purchase(id)`, `purchase_pending()`, `purchase_error()` |
| `store.achievements` | `StoreAchievements` | `unlock`, `is_unlocked`, `achievement_ids`, numeric stats `set_stat(id, f64)` / `stat(id)` |
| `store.cloud_saves` | `StoreCloudSaves` | small key/value saves, not a file API: `write`, `request_read`, `last_read`, `exists`, `remove`, `keys`, `bytes_used`, `bytes_total` |
| `store.presence` | `StorePresence` | `set_status(text)`, `own_name`, `friend_count`, `friend_names` |
| `store.identity` | `StoreIdentity` | a ticket proving who the user is, for another service to check with the store |

Services but `store.core` are optional. An absent one is not registered:
`find<T>` returns `nullptr`, its Luau functions `false`, empty or 0. There is
no capability flag.

`is_owned()` answers on the client only: no backend verifies a receipt with
a server. With no id it is the store's licence on
Steam, Stove and Microsoft Store, sign-in on GOG (which refuses an unlicensed
user), an Epic account on EGS, and readiness on the mobile stores, whose
install is the gate. A game with its own server checks ownership there,
with a `store.identity` ticket where the backend offers one.

Purchases and tickets are asynchronous through one shared slot: `purchase(id)`
begins one (`false` if it cannot); poll `purchase_pending()`, then
`purchase_error()` is empty on success. Identity is the same:
`request_ticket()` (`false` when one is pending or nobody is signed in),
`ticket_pending()`, then `ticket()` (base64) or `ticket_error()`;
`ticket_kind()` names the ticket as its consumers do (`"steam"`).
A cloud read is the same: `request_read(key)` (`false` while one is pending
or nobody is signed in), then `last_read()` holds the key and its status,
`pending` until it lands and then `found` (with the value), `missing` or
`failed`. Steam and GOG read their local cache, so the read lands before
`request_read` returns.

Only `store_steam` provides `store.identity`: an encrypted app ticket, at
most one a minute. The checking service needs the game's Steam
encrypted-ticket key (mod.io: on its dashboard). It is C++ only.

### Refresh: triggering the query behind a cache

Except on `store_steam`, whose reads go synchronously to the local client,
getters read a cache an asynchronous SDK query fills. Each interface but
`StoreIdentity` has a `refresh_*` virtual with an empty default body; a caller
that never refreshes reads `false`/empty/0 forever.

| Method | Ids |
|---|---|
| `StoreCore::refresh_ownership(dlc_id = {})` | Ignored by bulk backends (Play Billing, HMS, Samsung IAP, StoreKit, Stove, EOS). GOG has no bulk query and checks only the named DLC; an empty id does nothing there |
| `StoreIap::refresh_products(product_ids = {})` | Required by backends without a catalogue query (Play Billing, HMS, Samsung IAP, StoreKit); ignored by Steam, EOS, Stove and Microsoft Store |
| `StoreAchievements::refresh(stat_ids = {})` | Definitions, unlock state and stats refresh together. Stove has no bulk stat query and refreshes only the named stats (achievements still in bulk) |
| `StoreCloudSaves::refresh_keys()`, `StorePresence::refresh()` | none |

## Luau surface

`store/script-services.json` lists the bindings. List getters read the
snapshot the matching refresh took; indices are 0-based, and one out of range
returns an empty string.

| Area | Bindings |
|---|---|
| Core | `store_name`, `store_is_owned(id)` (empty id: the base app), `store_refresh_owned_dlc`, `store_refresh_dlc_ownership(id)`, `store_owned_dlcs`, `store_owned_dlc_count`, `store_owned_dlc_id(i)` |
| IAP | `store_set_product_id(id)`, `store_clear_product_ids`, `store_refresh_products`, `store_products` (`{id, title, price}`), `store_product_count`, `store_product_id(i)`, `store_product_title(i)`, `store_product_price(i)`, `store_purchase(id)`, `store_purchase_pending`, `store_purchase_error` |
| Achievements | `store_unlock_achievement(id)`, `store_is_achievement_unlocked(id)`, `store_refresh_achievement_ids`, `store_refresh_stat(id)`, `store_achievements`, `store_achievement_count`, `store_achievement_id(i)`, `store_set_stat(id, n)`, `store_stat(id)` |
| Cloud saves | `store_cloud_save_write(key, value)`, `store_cloud_save_request_read(key)`, `store_cloud_save_read_status`, `store_cloud_save_read_key`, `store_cloud_save_read_value`, `store_cloud_save_exists`, `store_cloud_save_remove`, `store_refresh_cloud_save_keys`, `store_cloud_save_keys`, `store_cloud_save_key_count`, `store_cloud_save_key(i)`, `store_cloud_bytes_used`, `store_cloud_bytes_total` |
| Presence | `store_set_presence(text)`, `store_own_name`, `store_friend_count`, `store_refresh_friend_names`, `store_friends`, `store_friend_name(i)` |

Each `store_refresh_*` starts the refresh, then copies the cache as it is, so on an asynchronous backend the answer appears in a later
call's snapshot. It returns `false` only when the service is absent.
`store_set_product_id` builds the list `store_refresh_products` passes on,
each id once and at most 256 of them, each 1 to 256 bytes; it returns
`false` for an id it refuses.
`store_refresh_dlc_ownership(id)` and `store_refresh_stat(id)` reach GOG's
single-DLC and Stove's single-stat paths and are bulk refreshes elsewhere.

### Backend extras

A capability outside the neutral interface stays in its backend, with no
service and its own `host.store_<name>_*` bindings.

| Backend | Extras |
|---|---|
| `store_steam` | `store_steam_workshop_*` (publish, subscribe, install, download), `store_steam_leaderboard_*`, `store_steam_overlay_*` |
| `store_egs` | `store_egs_leaderboard_*` (read only), `store_egs_overlay_*` (friends, block, report, profile), `store_egs_mods_*` (list, install, uninstall, update) |
| `store_stove` | `store_stove_pcbang_*`: login, logout, status, `is_pc_bang`, `is_premium` |
| `store_microsoft` | `store_microsoft_rate_review_*`: the native Store rating dialog |
| `store_google_play` | `store_google_play_sign_in`, `_sign_in_pending`, `_authenticated`, `store_google_play_leaderboard_*` |
| `store_app_store` | `store_app_store_leaderboard_*` |

Extras take indices into cached lists, never SDK handles, and return
booleans rather than an SDK enum. EOS leaderboards have no upload: a
leaderboard is tied to a stat server-side, so a score goes through
`store_set_stat`. EOS mods cover Epic-launcher-installed mods only (no
publishing); mutating calls take an index into the refreshed list because EOS
needs the full mod identifier. STOVE's PC Bang (Korean internet cafe)
benefits are pushed: after login the SDK re-sends them every 4 minutes.

## Backends

| Backend | Storefront | Platforms | Services | Config | SDK |
|---|---|---|---|---|---|
| `store_steam` | Steamworks | Windows, Linux, macOS | core, iap, achievements, cloud_saves, presence, identity | `[store_steam]` `app_id` | `third_party/SteamSDK`, `NX_STORE_STEAM_SDK_DIR` |
| `store_egs` | Epic Online Services | Windows, Linux, macOS | core, iap, achievements, cloud_saves, presence | `[store_egs]` `product_id`, `sandbox_id`, `deployment_id`, `client_id`, `client_secret`, optional `encryption_key` | `third_party/EOSSDK`, `NX_STORE_EGS_SDK_DIR` |
| `store_gog` | GOG Galaxy | Windows | core, achievements, cloud_saves, presence | `[store_gog]` `client_id`, `client_secret` | `third_party/GogSdk`, `NX_STORE_GOG_SDK_DIR` |
| `store_stove` | STOVE (Smilegate) | Windows | core, iap, achievements | `[store_stove]` `environment`, `game_id`, `application_key`, `shop_key` | `third_party/StoveSdk`, `NX_STORE_STOVE_SDK_DIR` |
| `store_microsoft` | Microsoft Store | Windows | core, iap | none | C++/WinRT headers in the Windows SDK |
| `store_google_play` | Play Billing, Play Games Services | Android | core, iap, achievements, cloud_saves | none | Maven `billing`, `play-services-games-v2` |
| `store_app_gallery` | Huawei HMS IAP Kit | Android | core, iap | build time: the project's `android/agconnect-services.json` | Maven `com.huawei.hms:iap`, AGConnect Gradle plugin |
| `store_galaxy_store` | Samsung IAP | Android | core, iap | none | `.aar` in `third_party/` |
| `store_app_store` | StoreKit, Game Center | iOS | core, iap, achievements, cloud_saves | none | system frameworks |

A backend that cannot start (no config, client, package identity or Android
activity, or a failed SDK init) logs why and stays idle, its services
registered and answering `false`/empty.

### Desktop backends

The four SDK backends pump their SDK in `store_<name>.pump` in `Update`,
pinned to the main thread, where each SDK expects its callbacks pumped.

- `store_steam`: outside Shipping it writes `steam_appid.txt` from `app_id`
  so `SteamAPI_Init` works without the Steam client launching the game.
  Shipping does not: the client names the app, and the file would let the
  game start outside it.
- `store_egs`: a silent device-id login unlocks achievements, stats, cloud saves
  and leaderboards. Entitlements, purchases, presence and friends need an Epic
  account session with no headless form: the module tries a cached login
  (persistent auth) and those answer empty/`false` without one. `unlock()`
  updates the cache before EOS confirms. Without `encryption_key` a
  64-character placeholder lets EOS configure Player Data Storage; set a real
  key before using cloud saves.
- `store_gog`: DLC ownership, stats and friends arrive through listeners.
  Galaxy calls return no error; the module checks `galaxy::api::GetError()`. Sign-in needs a running
  GOG Galaxy client. No purchase API, so no `store.iap`;
  byte counts are 0 (no quota call).
- `store_stove`: the launcher signs the user in; the SDK has no login call.
  Callbacks are function pointers without user data, so services dispatch
  through a static current instance, safe because one backend is active.
  Achievements are computed server-side from stats crossing goals, so
  `unlock()` always refuses; stats and unlock state work. No cloud-save or
  presence API.
- `store_microsoft`: `Windows.Services.Store` resolves everything from
  package identity. An unpackaged executable, which `nx.py build` produces, gets
  `APPMODEL_ERROR_NO_PACKAGE` (`GetCurrentPackageFullName()`) and stays idle.
  WinRT completes on its thread pool, so caches are mutex-guarded.
  Achievements, saves and friends are in the separate Xbox/GDK SDK.

### Mobile backends

These SDKs cannot check base-app ownership (the store gates install), so
`is_owned()` with no id is `true` once ready. A purchase is a durable
entitlement, acknowledged (or finished) and never consumed: consumable
currency is not supported. Play Billing and Galaxy Store refund an
unacknowledged purchase, so a re-query acknowledges what it finds.

The Android stores have no native API. Each backend has a Kotlin shim in
`android/java/com/nx2d/runtime/` (as `NxGooglePlayBilling.kt`) of
`@JvmStatic` functions the C++ calls through JNI, answering through
JNI-exported C++ functions. The JNI toolkit is `nx::android`
(`core/foundation/platform/android_jni.h`); `run_java` runs each Java call on
the main thread, because Java fails on a fiber stack. Nothing always-compiled
references a shim, so a build without the module carries none of it.

The shims answer on a Java thread, which only hands its result over under a
lock; `store_<name>.pump` in `Update` publishes it into the caches the
services read. Undeclared, the pump runs alone, so a cache, and a
`purchase_error()` view into it, changes only between the frame's other
systems.

- `store_google_play`: Billing and Play Games Services have separate
  readiness. Play Games provides achievements and cloud saves (Snapshots);
  `store_google_play_sign_in` shows Google's overlay. Numeric stats refuse
  (no stat store apart from incremental achievements). Snapshot conflicts are
  left to `RESOLUTION_POLICY_MOST_RECENTLY_MODIFIED`. A purchase succeeds
  when its product comes back PURCHASED or already owned, and the product
  joins `owned_dlc_ids()` then; a PENDING one keeps `purchase_pending()`
  until Play settles it. Every product is a durable entitlement.
  `AchievementsClient.unlock()` has no completion callback, so the cache
  updates when the call returns. Friends need separate authorization, so no
  `store.presence`.
- `store_app_gallery`: HMS's purchase flow and `isEnvReady()` (which may ask
  for a HUAWEI ID) return through `onActivityResult`; the shim registers with
  `NxActivity.registerActivityResultHandler()`, a module-agnostic hook.
  HUAWEI Game Service is not integrated.
- `store_galaxy_store`: `IapHelper` launches checkout itself; no
  activity-result hook.
- `store_app_store`: Objective-C++ calls classic StoreKit (`SKPaymentQueue`),
  not StoreKit 2, whose async/await APIs have no Objective-C bridge. Purchases
  need `SKPaymentQueue.canMakePayments` (parental controls can clear it).
  `refresh_ownership()` calls `restoreCompletedTransactions`; restored
  transactions arrive through `updatedTransactions:` like fresh ones, and all
  are finished at once, since StoreKit never redelivers a finished one. Game
  Center provides achievements and cloud saves (Saved Games) with three
  limits: sign-in is silent (the engine cannot present
  `authenticateHandler`'s view controller), so only a player already signed
  in is seen; numeric stats refuse; Saved Games conflicts are not resolved.
  GameKit handlers land on any thread, so its caches are mutex-guarded. The
  friends list needs per-player authorization since iOS 14, so no
  `store.presence`.

## Build exclusion

A backend is a module with `NX_MODULE_STORE_<NAME>`, off by default.
`python nx.py modules <project> --add store --add store_steam` adds both to
`project.json`'s `"modules"`; `nx.py build --project` sets
`-DNX_MODULE_<NAME>=ON` or `OFF` for every known module, so a Steam-only
project cannot compile another backend in.

Each backend's `CMakeLists.txt` returns with a "skipped" status on a platform
outside its list before resolving its SDK. `nx_module()`'s `PLATFORMS` gate
runs too late: a module list is not per-platform, so an Android build of a
project with `store_gog` still passes `-DNX_MODULE_STORE_GOG=ON`.

## Config convention

Each desktop SDK backend reads `/config/store_<name>.ini` with
`nx::ini::load` in `on_attach`, authored at `assets/config/store_<name>.ini`
and cooked to `store_<name>.ini.nxb`, which is all Shipping reads. A missing
key is a warning naming file and key. One file per backend, so a Steam-only
project never sees EOS's schema and can keep credential files out of version
control one by one.

The other five have no config: their SDKs take no developer id or secret and
resolve everything from the package or bundle identity and the store client.
`store_app_gallery`'s credential is the build-time `agconnect-services.json`;
`store_galaxy_store`'s is the `.aar`.

## SDK delivery convention

A storefront SDK is never committed. Steamworks, EOS, GOG Galaxy, STOVE and
Samsung IAP are partner-gated; Microsoft Store and StoreKit ship with their
platform SDKs; Play Billing and HMS IAP are public Maven dependencies.

- A desktop SDK goes in the module's gitignored `third_party/`, or
  `NX_STORE_<NAME>_SDK_DIR` names it. `NxStore<Name>.cmake` resolves it
  (`_nx_resolve_vendor_root`) into an `IMPORTED SHARED` target
  (`_nx_imported_shared_library`, which stages the runtime beside the
  executable). A missing SDK is a `FATAL_ERROR` naming the download page.
  `nx_module_prebuilt()`, a static-library convention for a developer's own
  middleware, is not used.
- A Maven-backed Android backend has no CMake vendoring; its dependency is in
  the module's `android/build.gradle.kts`.
- The Samsung IAP `.aar` goes in `modules/store_galaxy_store/third_party/` as
  a `fileTree` dependency. Without it the build fails with a
  `GradleException` naming the directory, not a Kotlin "unresolved
  reference".

## Android Gradle wiring

`android/app/build.gradle.kts` never names a backend. For each enabled module
with `modules/<name>/android/build.gradle.kts` it publishes `nxProjectDir`
and `nxEngineRoot` through `extra` and runs the script with
`apply(from = ...)` in `:app`'s own project (same manifest and namespace).
Gradle makes no type-safe accessors for an applied script, so configurations
are strings: `"implementation"(...)`, as in `store_google_play`'s script.

The Huawei AGConnect plugin has no `plugins{}` marker, only the
buildscript-classpath form, and `buildscript{}` must come first in a script,
before the enabled modules are known. So `store_app_gallery` ships
`android/settings.properties` (`repository=`, `buildscriptClasspath=`,
`catalogPluginAlias=`, `catalogPluginId=`), which two engine files scan in
every module directory on disk:

- `settings.gradle.kts` adds the repository and backfills an empty `libs`
  catalog with the alias: AGConnect reads the Android Gradle Plugin version
  from `libs.plugins.android.application` when there is no classic
  `com.android.tools.build:gradle` classpath entry, and fails
  (`Catalog named libs doesn't exist`) otherwise.
- The root `build.gradle.kts` adds the repository and classpath. Not `:app`:
  a `buildscript{}` there disables type-safe accessors for its `android{}`
  DSL. Subprojects inherit the root classpath, so the module script can
  `apply(plugin = "com.huawei.agconnect")`.

That script first copies the project's `android/agconnect-services.json` into
`:app`, since the plugin reads it at configuration time, and throws a
`GradleException` naming the path when it is missing. A real file comes from
AppGallery Connect (a verified Huawei developer account with Merchant
Service).

The shared `android/app/src/main/AndroidManifest.xml` carries two entries,
because only the application module can resolve a merge conflict:
`tools:replace="android:allowBackup"` (HMS IAP sets `allowBackup="false"`) and
Samsung's `com.samsung.android.iap.permission.BILLING`, which its `.aar` does
not merge. Both are inert without those modules.

## Adding a new backend

Follow `modules/store_steam`: `NxStore<Name>.cmake` if it vendors an SDK;
`store_<name>_module.cpp` providing `store.core` plus the optional services
the SDK supports, reading `store_<name>.ini` in `on_attach`;
`store_<name>_config.h/.cpp`; `manifest.json`; `tests/`. Give the platform
list to both the early `return()` and `nx_module(... PLATFORMS)`. A backend
with no SDK and no config follows `modules/store_microsoft`.
A numeric product or app id is read with `store::parse_id` (`store_id.h`),
which refuses anything but whole decimals that fit. An SDK that aggregates
stats rather than setting them (EOS ingests, Stove modifies) turns `set_stat`
into what it sends with `store::stat_ingest` (`store_stat.h`): for a stat the
config's `sum_stats` lists, the rise from the value last read or set.
