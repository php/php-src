--TEST--
Closing a bz2 stream reports success
--EXTENSIONS--
bz2
--FILE--
<?php
$file = __DIR__ . '/bz2_close_return_value.bz2';

$bz = bzopen($file, 'w');
bzwrite($bz, 'Hello');
var_dump(bzclose($bz));

$bz = bzopen($file, 'r');
var_dump(bzread($bz));
var_dump(bzclose($bz));

$fp = fopen('compress.bzip2://' . $file, 'w');
fwrite($fp, 'World');
var_dump(fclose($fp));

var_dump(file_put_contents('compress.bzip2://' . $file, 'Hello World'));
var_dump(copy('compress.bzip2://' . $file, 'compress.bzip2://' . $file . '.copy'));
var_dump(file_get_contents('compress.bzip2://' . $file . '.copy'));
?>
--CLEAN--
<?php
@unlink(__DIR__ . '/bz2_close_return_value.bz2');
@unlink(__DIR__ . '/bz2_close_return_value.bz2.copy');
?>
--EXPECT--
bool(true)
string(5) "Hello"
bool(true)
bool(true)
int(11)
bool(true)
string(11) "Hello World"
