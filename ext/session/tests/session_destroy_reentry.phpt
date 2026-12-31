--TEST--
session_destroy(): destructors of session values use the session API
--EXTENSIONS--
session
--SKIPIF--
<?php include('skipif.inc'); ?>
--INI--
session.use_cookies=0
session.cache_limiter=
session.serialize_handler=php_serialize
session.save_handler=files
--FILE--
<?php
class Call {
    public function __construct(private Closure $callback) {}
    public function __destruct() {
        ($this->callback)();
    }
}
function destroy(Closure $callback) {
    session_start();
    $_SESSION['call'] = new Call($callback);
    unset($_SESSION);
    session_destroy();
}

ob_start();

echo "session_reset():\n";
destroy(fn() => var_dump(session_reset()));
var_dump(session_status() === PHP_SESSION_NONE);

echo "session_decode():\n";
destroy(fn() => var_dump(session_decode('a:1:{s:1:"x";i:1;}')));
var_dump(session_status() === PHP_SESSION_NONE);

echo "session_start():\n";
destroy(function () {
    var_dump(session_start());
    $_SESSION['x'] = 1;
});
var_dump(session_status() === PHP_SESSION_ACTIVE, $_SESSION);
session_destroy();
?>
--EXPECTF--
session_reset():
bool(false)
bool(true)
session_decode():

Warning: session_decode(): Session data cannot be decoded when there is no active session in %s on line %d
bool(false)
bool(true)
session_start():
bool(true)
bool(true)
array(1) {
  ["x"]=>
  int(1)
}
