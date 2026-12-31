--TEST--
opcache_compile_file() with $declare=false does not run destructors without the functions of the request
--EXTENSIONS--
opcache
--INI--
opcache.enable=1
opcache.enable_cli=1
opcache.file_update_protection=0
zend.enable_gc=1
--FILE--
<?php
class Cycle {
    public static int $missing = 0;
    public $self;

    function __destruct() {
        if (!function_exists('declared_by_request')) {
            self::$missing++;
        }
    }
}

function declared_by_request() {}

$code = '<?php';
for ($i = 0; $i < 200; $i++) {
    $code .= " const K$i = [[1, $i]][0]; class C$i { const A = [[$i, 2]][0]; const B = self::A + [5]; }";
}
$file = __DIR__ . '/opcache_compile_file_declare_gc.inc';
file_put_contents($file, $code);

gc_collect_cycles();
for ($i = 0; $i < 9900; $i++) {
    $cycle = new Cycle;
    $cycle->self = $cycle;
}

var_dump(opcache_compile_file($file, false), Cycle::$missing, gc_enabled());
?>
--CLEAN--
<?php
@unlink(__DIR__ . '/opcache_compile_file_declare_gc.inc');
?>
--EXPECT--
bool(true)
int(0)
bool(true)
