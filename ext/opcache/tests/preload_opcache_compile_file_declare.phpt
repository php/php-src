--TEST--
opcache_compile_file() with $declare=false is an error during preloading
--INI--
opcache.enable=1
opcache.enable_cli=1
opcache.preload={PWD}/preload_opcache_compile_file_declare.inc
--EXTENSIONS--
opcache
--SKIPIF--
<?php
if (PHP_OS_FAMILY == 'Windows') die('skip Preloading is not supported on Windows');
?>
--FILE--
<?php
echo "OK\n";
?>
--EXPECT--
opcache_compile_file(): Argument #2 ($declare) must be true during preloading
OK
