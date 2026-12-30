--TEST--
opcache_compile_file() with $declare=false caches a file without declaring its symbols
--EXTENSIONS--
opcache
--INI--
opcache.enable=1
opcache.enable_cli=1
opcache.file_update_protection=0
--FILE--
<?php
$v1 = __DIR__ . '/opcache_compile_file_declare_v1.inc';
$v2 = __DIR__ . '/opcache_compile_file_declare_v2.inc';
$v3 = __DIR__ . '/opcache_compile_file_declare_v3.inc';

$code = <<<'PHP'
<?php
$obj = new CompileOnlyHoisted();
function compile_only_func() { return '%s'; }
class CompileOnlyHoisted {}
class CompileOnlyChild extends ArrayObject {}
interface CompileOnlyIface {}
PHP;
file_put_contents($v1, sprintf($code, 'v1'));
file_put_contents($v2, sprintf($code, 'v2'));
file_put_contents($v3, sprintf($code, 'v3'));

foreach (['new', 'cached'] as $state) {
    echo $state, "\n";
    var_dump(opcache_compile_file($v1, false), opcache_compile_file($v2, declare: false));
    var_dump(opcache_is_script_cached($v1), opcache_is_script_cached($v2));
    var_dump(function_exists('compile_only_func'));
    foreach (['CompileOnlyHoisted', 'CompileOnlyChild', 'CompileOnlyIface'] as $name) {
        var_dump(class_exists($name, false) || interface_exists($name, false));
    }
    var_dump(array_intersect([$v1, $v2], get_included_files()));
}

echo "required\n";
require_once $v2;
var_dump(compile_only_func(), $obj, class_exists('CompileOnlyChild', false));

echo "already declared\n";
var_dump(opcache_compile_file($v3, false), opcache_is_script_cached($v3), compile_only_func());
?>
--CLEAN--
<?php
@unlink(__DIR__ . '/opcache_compile_file_declare_v1.inc');
@unlink(__DIR__ . '/opcache_compile_file_declare_v2.inc');
@unlink(__DIR__ . '/opcache_compile_file_declare_v3.inc');
?>
--EXPECTF--
new
bool(true)
bool(true)
bool(true)
bool(true)
bool(false)
bool(false)
bool(false)
bool(false)
array(0) {
}
cached
bool(true)
bool(true)
bool(true)
bool(true)
bool(false)
bool(false)
bool(false)
bool(false)
array(0) {
}
required
string(2) "v2"
object(CompileOnlyHoisted)#%d (0) {
}
bool(true)
already declared
bool(true)
bool(true)
string(2) "v2"
