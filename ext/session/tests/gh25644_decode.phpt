--TEST--
GH-25644 (session_decode() from __serialize() while session is being saved)
--EXTENSIONS--
session
--SKIPIF--
<?php include('skipif.inc'); ?>
--INI--
session.use_cookies=0
session.cache_limiter=
session.gc_probability=0
session.save_handler=files
session.serialize_handler=php
--FILE--
<?php
class Boom {
    public $a = 1;

    public function __serialize(): array {
        var_dump(session_decode(''));
        return ['a' => $this->a];
    }
}

session_start();
$_SESSION['s'] = new Boom();
var_dump(session_write_close());
echo "Done\n";
?>
--EXPECTF--
Warning: session_decode(): Session data cannot be decoded while it is being encoded in %s on line %d
bool(false)
bool(true)
Done
