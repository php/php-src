--TEST--
consumed filter with seek to start only
--FILE--
<?php
$name = __DIR__ . '/consumed_filter_seek.tmp';
file_put_contents($name, "l1\nl2\nl3\n");

$f = fopen($name, 'r');
stream_filter_append($f, 'consumed');
var_dump(fread($f, 3));
var_dump(fseek($f, 0, SEEK_SET));
var_dump(stream_get_contents($f));
var_dump(fseek($f, 0, SEEK_SET));
var_dump(fgets($f));
var_dump(fseek($f, 3, SEEK_SET));
fclose($f);
?>
--CLEAN--
<?php
@unlink(__DIR__ . '/consumed_filter_seek.tmp');
?>
--EXPECTF--
string(3) "l1
"
int(0)
string(9) "l1
l2
l3
"
int(0)
string(3) "l1
"

Warning: fseek(): Stream filter consumed is seekable only to start position in %s on line %d
int(-1)
