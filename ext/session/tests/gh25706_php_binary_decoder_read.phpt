--TEST--
GH-25706 (session_decode() with the php_binary decoder: destructor of a replaced value reads $_SESSION)
--EXTENSIONS--
session
--SKIPIF--
<?php include('skipif.inc'); ?>
--INI--
session.use_cookies=0
session.cache_limiter=
session.serialize_handler=php_binary
session.save_handler=files
--FILE--
<?php
class ReadOnDestruct {
    public function __destruct() {
        foreach ($_SESSION as $key => $value) {
            var_dump($key, $value);
        }
        $GLOBALS['keep'] = $_SESSION;
    }
}

ob_start();
session_start();
$_SESSION['a'] = new ReadOnDestruct();
$_SESSION['pad'] = 'pad';
session_decode("\x01as:3:\"new\";\x01bi:2;");
var_dump($keep === $_SESSION, $keep);
session_destroy();
?>
--EXPECT--
string(1) "a"
string(3) "new"
string(3) "pad"
string(3) "pad"
string(1) "b"
int(2)
bool(true)
array(3) {
  ["a"]=>
  string(3) "new"
  ["pad"]=>
  string(3) "pad"
  ["b"]=>
  int(2)
}
