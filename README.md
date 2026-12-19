# Syphax-Web

C11 · HTTP/1.1 · HTML · WebAssembly · CMake 3.22+ · [MIT](LICENSE)

## Build

| Target | Build | Run |
| --- | --- | --- |
| Linux | `./build.sh` | `./bin/01_http` |
| Windows | `build.bat` | `bin\01_http.exe` |

| Flag | Feature | Dependency |
| --- | --- | --- |
| `-tls` | HTTPS + encrypted tokens | OpenSSL |
| `-crypto` | Encrypted tokens | OpenSSL |
| `-sqlite` | SQLite | SQLite3 |
| `-postgres` | PostgreSQL | libpq |
| `-db` | Both databases | SQLite3 + libpq |
| `-release` | Release build | — |

## Examples

| Source | Build | Run |
| --- | --- | --- |
| [01 HTTP](examples/01_http/) | `./build.sh` | `./bin/01_http` |
| [02 HTTPS](examples/02_https/) | `./build.sh -tls` + [WASM](#webassembly) | `./bin/02_https` |
| [03 Static site](examples/03_static_site/) | `./build.sh -tls` + [WASM](#webassembly) | `./bin/03_static_site` |
| [04 Live queue](examples/04_live_queue/) | `./build.sh -tls` + [WASM](#webassembly) | `./bin/04_live_queue` |
| [05 Folder app](examples/05_folder_app/) | `./build.sh -tls` + [WASM](#webassembly) | `./bin/05_folder_app` |
| [06 Session login](examples/06_session_login/) | `./build.sh -tls` + [WASM](#webassembly) | `./bin/06_session_login` |
| [07 Database](examples/07_database/) | `./build.sh -sqlite` + [WASM](#webassembly) | `./bin/07_database` |
| [08 Calendar](examples/08_client/) | [Emscripten](#webassembly) | [Calendar](http://127.0.0.1:8080/) |

[HTTP :8000](http://127.0.0.1:8000) · [HTTPS :8000](https://127.0.0.1:8000)

```sh
export SYPHAX_WEB_TLS_CERT=/path/to/cert.pem
export SYPHAX_WEB_TLS_KEY=/path/to/key.pem
export SYPHAX_WEB_DB_URL=sqlite://app.db
```

## WebAssembly

Emscripten · Examples 02–08 · `bin/public/<example>/`

```sh
emcmake cmake -S . -B build/wasm -DSYPHAX_WEB_BUILD_EXAMPLES=ON
cmake --build build/wasm
```

### Calendar · Python 3 · Temporal API

```sh
python3 -m http.server 8080 --bind 127.0.0.1 --directory bin/public/08_client
```

## Minimal app

### `server.c`

```c
#include "server.h"

static void handle(sw_connection* c, const sw_http_message* req, void* ctx) {
    (void)ctx;
    if (sw_http_is(req, "GET", "/hello")) {
        sw_http_replyf(c, 200, "text/plain", "Hello!");
        return;
    }
    sw_http_serve_path(c, "public", sw_http_path_is(req, "/") ? "/index.html" : req->uri);
}

int main(void) {
    return sw_server_listen("http://127.0.0.1:8000", NULL, handle, NULL);
}
```

### `public/index.html`

```html
<!doctype html>
<html lang="en">
<meta charset="utf-8">
<title>Syphax-Web</title>
<button id="hello">Say hello</button>
<output id="result"></output>
<script src="client.js"></script>
</html>
```

### `client.c`

```c
#include "client.h"

static void received(const sw_result* result, void* ctx) {
    (void)ctx;
    sw_set_text(sw_get("#result"),
        result->error ? "Request failed" : (const c8*)result->data);
}

static b8 hello(const sw_event* event, void* ctx) {
    (void)event;
    (void)ctx;
    sw_fetch(&(sw_fetch_desc){
        .url = "/hello",
        .done = received
    });
    return false;
}

int main(void) {
    return !sw_on("click", "#hello", hello, NULL);
}
```

### Linux + Emscripten

```sh
./build.sh
cc -Iinclude server.c build/libsyphax_web.a -pthread -lm -o bin/server
emcc -Iinclude client.c build/wasm/libsyphax_web.a --js-library src/browser.js -o public/client.js
./bin/server
```

## Install & link

```sh
cmake --install build --prefix "$HOME/.local"
```

```cmake
find_package(syphax_web CONFIG REQUIRED)
target_link_libraries(app PRIVATE syphax_web::syphax_web)
```

## API

| Header | Usage |
| --- | --- |
| [server.h](include/server.h) | Routes, forms, cookies, sessions, tokens, uploads, static files |
| [client.h](include/client.h) | DOM, events, dialogs, tabs, tables, calendars, fetch, WebSockets |
| [db.h](include/db.h) | SQLite, PostgreSQL · `?` placeholders · binds from 1 · columns from 0 |
| [translator.h](include/translator.h) | `sw_t(tr, "ja", "Routes")` · [translations.json](resources/translations.json) |
| [utility.h](include/utility.h) | `sw_matches_query(text, query, false)` |
| [base/](include/base/) | Types, memory, strings, arrays, JSON, threads |
