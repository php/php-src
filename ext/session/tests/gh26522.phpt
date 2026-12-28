--TEST--
GH-26522 (Use-after-free after a failed php_binary session decode)
--EXTENSIONS--
session
--SKIPIF--
<?php include('skipif.inc'); ?>
--INI--
session.serialize_handler=php_binary
--FILE--
<?php
// A valid entry (key "a", value 1), then a key length exceeding the data.
const PAYLOAD = "\x01ai:1;\x7f";

class Handler implements SessionHandlerInterface, SessionIdInterface, SessionUpdateTimestampHandlerInterface
{
    public function open(string $path, string $name): bool { return true; }
    public function close(): bool { return true; }
    public function read(string $id): string|false { return PAYLOAD; }
    public function write(string $id, string $data): bool { return true; }
    public function destroy(string $id): bool
    {
        var_dump($_SESSION);
        session_decode('');
        return true;
    }
    public function gc(int $max_lifetime): int|false { return 0; }
    public function create_sid(): string { return 'sid'; }
    public function validateId(string $id): bool { return true; }
    public function updateTimestamp(string $id, string $data): bool { return true; }
}

ob_start();

echo "-- reference to \$_SESSION --\n";
session_start();
$ref = &$_SESSION;
session_decode(PAYLOAD);
var_dump($ref);
session_start();
$_SESSION['b'] = $ref['a'];
session_decode('');
var_dump($_SESSION['b']);
session_destroy();
unset($ref);

echo "-- decode in destroy() --\n";
session_set_save_handler(new Handler());
session_start();
echo "Done\n";
?>
--EXPECTF--
-- reference to $_SESSION --

Warning: session_decode(): Failed to decode session object. Session has been destroyed in %s on line %d
array(1) {
  ["a"]=>
  int(1)
}
int(1)
-- decode in destroy() --
array(1) {
  ["a"]=>
  int(1)
}

Warning: session_start(): Failed to decode session object. Session has been destroyed in %s on line %d
Done
