--TEST--
php_serialize handler unwraps a top-level reference in session data
--EXTENSIONS--
session
--INI--
session.serialize_handler=php_serialize
--FILE--
<?php
session_start();
var_dump(session_decode('a:1:{s:1:"b";R:1;}'));
$copy = $_SESSION;
var_dump(array_keys($copy));
?>
--EXPECT--
bool(true)
array(1) {
  [0]=>
  string(1) "b"
}
