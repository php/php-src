--TEST--
opcache_compile_file() with $declare=false returns false for a file that cannot be cached
--EXTENSIONS--
opcache
--INI--
opcache.enable=1
opcache.enable_cli=1
opcache.file_update_protection=0
opcache.max_file_size=100
--FILE--
<?php
$file = __DIR__ . '/opcache_compile_file_declare_uncacheable.inc';
file_put_contents($file, '<?php function compile_only_too_large() {} //' . str_repeat('x', 200));

var_dump(opcache_compile_file($file, false));
var_dump(function_exists('compile_only_too_large'));
var_dump(opcache_compile_file($file));
var_dump(function_exists('compile_only_too_large'));
?>
--CLEAN--
<?php
@unlink(__DIR__ . '/opcache_compile_file_declare_uncacheable.inc');
?>
--EXPECT--
bool(false)
bool(false)
bool(true)
bool(true)
