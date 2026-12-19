--TEST--
msg_receive() unwraps top-level reference from unserialized self-referential object
--EXTENSIONS--
sysvmsg
--SKIPIF--
<?php
if (!function_exists('ftok')) die('skip needs ftok');
?>
--FILE--
<?php

$key = ftok(__FILE__, 'r');
$q = msg_get_queue($key, 0600);
try {
	$obj = new stdClass();
	$obj->self = &$obj;

	var_dump(msg_send($q, 1, $obj));

	$msgtype = 0;
	$out = null;
	var_dump(msg_receive($q, 0, $msgtype, 4096, $out));
	var_dump($out instanceof stdClass);
	var_dump($out->self === $out);
} finally {
	msg_remove_queue($q);
}
echo "Done\n";
?>
--EXPECT--
bool(true)
bool(true)
bool(true)
bool(true)
Done
