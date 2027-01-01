--TEST--
opcache_compile_file() with $declare=false returns false when a read-only file cache cannot store the file
--EXTENSIONS--
opcache
--INI--
opcache.enable=1
opcache.enable_cli=1
opcache.jit=disable
opcache.file_update_protection=0
opcache.file_cache="{TMP}"
opcache.file_cache_only=1
opcache.file_cache_read_only=1
--FILE--
<?php
$file = __DIR__ . '/opcache_compile_file_declare_file_cache_read_only.inc';
file_put_contents($file, '<?php function compile_only_read_only() {}');

var_dump(opcache_compile_file($file, false));
var_dump(function_exists('compile_only_read_only'));
var_dump(opcache_compile_file($file));
var_dump(function_exists('compile_only_read_only'));
?>
--CLEAN--
<?php
@unlink(__DIR__ . '/opcache_compile_file_declare_file_cache_read_only.inc');
?>
--EXPECT--
bool(false)
bool(false)
bool(true)
bool(true)
