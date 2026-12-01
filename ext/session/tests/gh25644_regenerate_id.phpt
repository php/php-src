--TEST--
GH-25644 (session_regenerate_id() from __serialize() while session is being saved)
--EXTENSIONS--
session
--SKIPIF--
<?php include('skipif.inc'); ?>
--INI--
session.use_cookies=0
session.cache_limiter=
session.gc_probability=0
session.save_handler=files
--FILE--
<?php
ob_start();

class Boom {
    public $a = 1;

    public function __serialize(): array {
        var_dump(session_regenerate_id());
        return ['a' => $this->a];
    }
}

foreach (['php', 'php_binary', 'php_serialize'] as $i => $handler) {
    ini_set('session.serialize_handler', $handler);
    session_id('gh25644' . $i . bin2hex(random_bytes(4)));
    session_start();
    $_SESSION['s'] = new Boom();
    var_dump(session_write_close());
}

echo "Done\n";
ob_end_flush();
?>
--EXPECTF--
Warning: session_regenerate_id(): Session ID cannot be regenerated while session data is being encoded in %s on line %d
bool(false)
bool(true)

Warning: session_regenerate_id(): Session ID cannot be regenerated while session data is being encoded in %s on line %d
bool(false)
bool(true)

Warning: session_regenerate_id(): Session ID cannot be regenerated while session data is being encoded in %s on line %d
bool(false)
bool(true)
Done
