--TEST--
opcache_compile_file() with $declare=false runs an output callback with the functions of the request
--EXTENSIONS--
opcache
--INI--
opcache.enable=1
opcache.enable_cli=1
opcache.file_update_protection=0
--FILE--
<?php
$file = __DIR__ . '/opcache_compile_file_declare_output_callback.inc';
file_put_contents($file, '<?php function compile_only_broken() {} class C { public $a; public $a; }');

function shorten($message) {
    return strstr($message, 'Cannot') ? "callback\n" : $message;
}

ob_start(function ($message) {
    if (!function_exists('declared_in_callback')) {
        eval('function declared_in_callback() { return "declared"; }');
    }
    return shorten($message);
}, 1);
$result = opcache_compile_file($file, false);
ob_end_flush();

var_dump($result, function_exists('compile_only_broken'), declared_in_callback());
?>
--CLEAN--
<?php
@unlink(__DIR__ . '/opcache_compile_file_declare_output_callback.inc');
?>
--EXPECTF--
callback

Warning: Zend OPcache could not compile file %s in %s on line %d
bool(false)
bool(false)
string(8) "declared"
