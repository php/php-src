--TEST--
GH-25644 (session_abort() from __serialize() while session is being saved)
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
        var_dump(session_abort());
        return ['a' => $this->a];
    }
}

session_start();
$_SESSION['s'] = new Boom();
var_dump(session_write_close());
echo "Done\n";
?>
--EXPECTF--
Warning: session_abort(): Session cannot be aborted while session data is being encoded in %s on line %d
bool(false)
bool(true)
Done
