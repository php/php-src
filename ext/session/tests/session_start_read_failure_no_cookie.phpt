--TEST--
session_start() does not send the session cookie when reading fails
--EXTENSIONS--
session
--INI--
session.gc_probability=0
session.cache_limiter=
session.name=PHPSESSID
--CGI--
--FILE--
<?php
class H implements SessionHandlerInterface {
    public function open(string $path, string $name): bool { return true; }
    public function close(): bool { return true; }
    public function read(string $id): string|false { return false; }
    public function write(string $id, string $data): bool { return true; }
    public function destroy(string $id): bool { return true; }
    public function gc(int $max_lifetime): int|false { return 0; }
    public function create_sid(): string { return 'new-id'; }
    public function validateId(string $id): bool { return true; }
}
session_set_save_handler(new H);
session_id('fixed22');
var_dump(session_start());
echo "status: ", session_status() === PHP_SESSION_NONE ? "none" : session_status(), "\n";
$cookie = false;
foreach (headers_list() as $header) {
    if (str_starts_with($header, 'Set-Cookie:')) {
        $cookie = $header;
    }
}
echo "cookie: ", var_export($cookie, true), "\n";
echo "SID defined: ", var_export(defined('SID'), true), "\n";
?>
--EXPECTF--
Warning: session_start(): Failed to read session data: user (path: %S) in %s on line %d
bool(false)
status: none
cookie: false
SID defined: false
