--TEST--
php-cli.ini in search path is skipped when its absolute path exceeds MAXPATHLEN
--SKIPIF--
<?php
include "skipif.inc";
if (PHP_OS_FAMILY === "Windows") die("skip not for Windows");
?>
--FILE--
<?php
$dir = __DIR__ . "/ini_search_path_sapi_unresolvable";
@mkdir($dir);
file_put_contents("$dir/php-cli.ini", "foo=bar\n");

$relative = str_repeat("./", intdiv(PHP_MAXPATHLEN - strlen($dir), 2));
$proc = proc_open(
    [getenv("TEST_PHP_EXECUTABLE"), "-c", $relative . PATH_SEPARATOR . ".", "-r", 'var_dump(get_cfg_var("foo"));'],
    [1 => ["pipe", "w"]],
    $pipes,
    $dir
);
echo stream_get_contents($pipes[1]);
?>
--CLEAN--
<?php
@unlink(__DIR__ . "/ini_search_path_sapi_unresolvable/php-cli.ini");
@rmdir(__DIR__ . "/ini_search_path_sapi_unresolvable");
?>
--EXPECT--
string(3) "bar"
