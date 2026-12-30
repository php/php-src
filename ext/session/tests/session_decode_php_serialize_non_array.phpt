--TEST--
php_serialize handler rejects session data that is not an array
--EXTENSIONS--
session
--INI--
session.use_cookies=0
session.cache_limiter=
session.serialize_handler=php_serialize
--FILE--
<?php
$cases = [
    'N;',
    'b:0;',
    'b:1;',
    'i:1;',
    'd:1.5;',
    's:3:"abc";',
    'O:8:"stdClass":1:{s:1:"a";i:1;}',
    'a:1:{s:1:"a";i:1;}',
];

foreach ($cases as $data) {
    echo "$data\n";
    session_start();
    var_dump(session_decode($data));
    var_dump($_SESSION);
    session_abort();
}
?>
--EXPECTF--
N;

Warning: session_decode(): Failed to decode session object. Session has been destroyed in %s on line %d
bool(false)
array(0) {
}
b:0;

Warning: session_decode(): Failed to decode session object. Session has been destroyed in %s on line %d
bool(false)
array(0) {
}
b:1;

Warning: session_decode(): Failed to decode session object. Session has been destroyed in %s on line %d
bool(false)
array(0) {
}
i:1;

Warning: session_decode(): Failed to decode session object. Session has been destroyed in %s on line %d
bool(false)
array(0) {
}
d:1.5;

Warning: session_decode(): Failed to decode session object. Session has been destroyed in %s on line %d
bool(false)
array(0) {
}
s:3:"abc";

Warning: session_decode(): Failed to decode session object. Session has been destroyed in %s on line %d
bool(false)
array(0) {
}
O:8:"stdClass":1:{s:1:"a";i:1;}

Warning: session_decode(): Failed to decode session object. Session has been destroyed in %s on line %d
bool(false)
array(0) {
}
a:1:{s:1:"a";i:1;}
bool(true)
array(1) {
  ["a"]=>
  int(1)
}
