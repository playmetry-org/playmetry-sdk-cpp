# Playmetry SDK for PC

Static C++17 library that sends the events, purchases and ad revenue of a Windows or Linux game to **Playmetry**, a self-hosted game analytics server. It has no dependencies besides the standard library: the game gives it a way to make an HTTP POST and a place to keep a text between launches. Events go only to the Playmetry server you run.

Other platforms have SDKs of their own, where the platform itself is taken care of: [Java](https://github.com/playmetry-org/playmetry-sdk-java) for Android, [Objective-C](https://github.com/playmetry-org/playmetry-sdk-apple) for iOS and macOS, [JavaScript](https://github.com/playmetry-org/playmetry-sdk-js) for WebView and browsers.

## Features

- **Persistent queue** — up to 5000 unsent events are kept, the oldest are dropped first; `save()` gives them as a text for the game to store, and `restore()` takes it back at the next launch
- **Batches and retries** — a batch goes after 40 events, after 30 seconds and on `flush()`; failed requests are repeated with a pause from 2 seconds to 5 minutes, and the server stores a repeated batch once
- **Server time** — events are dated by the server's clock, and the device only counts the time that has passed; until the server answers for the first time, events carry the date of the device and the server corrects it
- **Install tokens** — when the server has them turned on, the SDK exchanges the build token for a token of this installation, keeps it in the saved state and renews it
- **Plan checks** — the server refuses an event that is not in the tracking plan or lacks a required parameter, and cuts off extra parameters; `getStatistics()` reports both as `refused` and `trimmed`
- **Purchases and ad revenue** — ready-made events; a purchase waits until the price of its product is known, and a purchase that the store reports twice is counted once
- **Consent** — `setConsent(false)` erases everything unsent and stops collecting
- **Split ids** — `setConfigSplitIds()` attaches the active remote config variants to the events tracked after it, except purchases and events with a date of their own
- **Session tracking** — optional: the game reports focus with `setActive()`, and the SDK sends `pm_focus` and `pm_blur` and starts a new session after more than 10 minutes away

## Requirements

- A C++17 compiler
- CMake 3.10 or newer, or your own build system: the files of [src](src) and the include path [include](include) are enough
- An HTTP client and a storage in the game or its engine
- A Playmetry server with a published tracking plan: its address, the project name and the build token

## Installation

Clone the version you need into the game:

```sh
git clone --branch 0.10.0 https://github.com/playmetry-org/playmetry-sdk-cpp.git
```

```cmake
add_subdirectory(playmetry-sdk-cpp)
target_link_libraries(MyGame PRIVATE Playmetry::Playmetry)
```

Or let CMake 3.14 or newer download it:

```cmake
include(FetchContent)

FetchContent_Declare(Playmetry
    GIT_REPOSITORY https://github.com/playmetry-org/playmetry-sdk-cpp.git
    GIT_TAG 0.10.0
)
FetchContent_MakeAvailable(Playmetry)

target_link_libraries(MyGame PRIVATE Playmetry::Playmetry)
```

In both cases the tests and `-Werror` of the library are off.

## Quick start

`sendRequest` and the storage of `loadedState` and `state` belong to the game, see [Platform notes](#platform-notes).

```cpp
#include "Playmetry/Playmetry.h"

Playmetry::ClientDesc desc;
desc.url = "https://playmetry.example.com/v1/ingest";
desc.registerUrl = "https://playmetry.example.com/v1/register";
desc.token = "build-token";
desc.project = "my_game";
desc.plan = "0123456789abcdef";    // printed by `playmetry plan lint`
desc.installId = installId;        // permanent for the installation, random
desc.sessionId = sessionId;        // new for every launch
desc.platform = "win";
desc.appVersion = "1.1.0";

Playmetry::Client client( desc, &sendRequest );

client.restore( loadedState );

client.track( "level_start", {{"level", 3}} );

Playmetry::ProductDesc product;
product.id = "coins_100";
product.price = 4.99;
product.currency = "EUR";
client.setProduct( product );

Playmetry::PurchaseDesc purchase;
purchase.transactionId = "1234-5678";
purchase.productId = "coins_100";
client.trackPurchase( purchase );

client.tick();                     // once a second
client.flush();                    // when the player leaves

if( client.hasUnsavedChanges() == true )
{
    Playmetry::String state;
    client.save( &state );
}
```

A complete program is [example/main.cpp](example/main.cpp). The methods can be called from any thread, and the answer to a request may come after the client is destroyed.

`getInstallId()` returns the id by which the server knows this installation. Show it on the support screen: it is needed to delete the player's data.

## Purchases and ad revenue

Money is sent as two events with fixed parameters. Both must be in the tracking plan.

| Event | Required parameters | Optional parameters |
|---|---|---|
| `purchase` | `amount`, `currency`, `product_id`, `transaction_id`, `quantity` | — |
| `ad_revenue` | `amount`, `currency`, `network`, `format` | `placement`, `ad_unit`, `mediation`, `precision` |

There is no need to build them by hand:

- `setProduct` remembers the price of one item as the store tells it, in whole units of the currency. The currency is a three-letter ISO 4217 code. Prices are not kept between launches, so set them on every launch.
- `trackPurchase` turns a transaction id, a product and a quantity (1 by default) into a `purchase` event; `amount` is the price multiplied by the quantity. The event goes with the next `tick()` and does not wait for a full batch. The method returns `false` when the purchase is not counted: the transaction id or the product is empty, the quantity is 0, there is no consent, or the purchase has already been counted since the launch. The server checks for repeated purchases once more.
- A purchase of a product without a price is held until `setProduct` is called for that product, after a restart too if the game keeps the state. The event keeps the time of the purchase, but the session and the user are those of the moment the price came. Up to 64 purchases are held; after that the oldest is dropped.
- `trackAdRevenue` sends an `ad_revenue` event for one shown ad. Without a currency set it is `USD`. An empty network or format goes as `unknown`, a negative amount as 0. Optional parameters are sent only when they are set, and the plan must list them.

## Platform notes

A PC has no common way to use the network and to keep files: every engine has its own. So the client counts, queues and decides, and the game gives it two things.

**Transport** is a function `void( const RequestDesc &, const LambdaResponse & )`. It makes one POST and calls the response exactly once: from any thread, at any moment, and also when the request could not even be started. It puts into `ResponseDesc` the HTTP status (0 if there was no answer), `Retry-After` in milliseconds and the body of the answer. The body is always needed: the server's time, the install token and the number of events that were not taken are in it. The timeout of the request must be shorter than `responseTimeoutMilliseconds`, 90 seconds by default. An example on libcurl is [example/CurlHelper.cpp](example/CurlHelper.cpp).

**Storage** is for the text that `save()` gives: return it to `restore()` at the next launch, before the first `track()`. Without it the events left in the queue and the purchases that wait for a price are lost. `restore()` does not take a damaged text and returns `false`; it does not stop the game.

- The environment is `prod` by default; set `desc.environment = "dev"` in the builds of developers.
- The SDK does not store the player's consent and takes it as given: until the player agrees, call `setConsent(false)` at every launch before `restore()`.
- `pm_focus` and `pm_blur` are sent only if the game calls `setActive()`. Both events must be in the plan.
- `setConfigSplitIds()` adds the `config_split_ids` parameter to later events, except purchases and events tracked with a date of their own. The parameter must be in the plan.
- One game needs one Playmetry SDK. Two of them would count every event twice.

## Shared behaviour

Playmetry has a separate SDK for each platform, without a common core, and all of them must behave the same. That behaviour is written down as scenarios in [playmetry-sdk-scenarios](https://github.com/playmetry-org/playmetry-sdk-scenarios), and every SDK has to pass them.

## Development

Clone the scenarios next to this repository and run the checks from here:

```sh
git clone https://github.com/playmetry-org/playmetry-sdk-scenarios.git ../playmetry-sdk-scenarios
../playmetry-sdk-scenarios/check.sh cpp
```

`check.sh` builds the library with warnings as errors, runs the tests and every scenario, and checks that the version is the same everywhere. The same without the script; `ctest --test-dir` needs CMake 3.20, and Visual Studio also needs `-C Debug` there:

```sh
cmake -S . -B build
cmake --build build
ctest --test-dir build --output-on-failure
```

| CMake option | Default | What it does |
|---|---|---|
| `PLAYMETRY_BUILD_TESTS` | on, off inside another project | Builds the tests |
| `PLAYMETRY_WARNINGS_AS_ERRORS` | on, off inside another project | Treats compiler warnings as errors |
| `PLAYMETRY_BUILD_EXAMPLE` | off | Builds the example, needs libcurl |
| `PLAYMETRY_SCENARIOS_DIR` | `../playmetry-sdk-scenarios/scenarios` | Where the scenarios are; without them that test is left out |

Under the sanitizers:

```sh
cmake -S . -B build-asan -DCMAKE_BUILD_TYPE=Debug "-DCMAKE_CXX_FLAGS=-fsanitize=address,undefined -fno-sanitize-recover=undefined"
cmake --build build-asan
ctest --test-dir build-asan --output-on-failure
```

For data races, the same with `-fsanitize=thread`.

The public headers are in [include/Playmetry](include/Playmetry), the implementation is in [src](src), the tests are in [tests](tests). The code follows the [code style of the Mengine engine](https://github.com/irov/Mengine/wiki/Codestyle). The example sends events to a running server; the plan of that server must have them, and CI does not run it.

To release a version:

1. Change the version everywhere it is written: [include/Playmetry/Config/Version.h](include/Playmetry/Config/Version.h) and two places in the Installation section of this file.
2. Push to `main` and wait for CI.
3. Tag that commit with the bare version number, without a `v`, and push the tag.

A published tag never moves: Swift Package Manager, JitPack and engines pin it. Any correction needs a new version.
