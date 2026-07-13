--TEST--
Test posix_fpathconf
--EXTENSIONS--
posix
--SKIPIF--
<?php
if (!function_exists("posix_pathconf")) die("skip only platforms with posix_pathconf");
?>
--FILE--
<?php
/* POSIX specifically allows implementations to ignore the first
 * argument if it will not affect the result. */
$result = posix_fpathconf(-1, POSIX_PC_PATH_MAX);
var_dump(($result == false && posix_errno() != 0) || is_int($result));
try {
	posix_fpathconf("string arg", POSIX_PC_PATH_MAX);
} catch (\TypeError $e) {
	echo $e::class, ': ', $e->getMessage(), "\n";
}
$fd = fopen(__DIR__, "r");
var_dump(posix_fpathconf($fd, POSIX_PC_PATH_MAX));
fclose($fd);
?>
--EXPECTF--
bool(true)
TypeError: posix_fpathconf(): Argument #1 ($file_descriptor) must be of type int|resource, string given
int(%d)
