--TEST--
UAF on EX(func)->common.function_name when freeing property hook trampolines
--EXTENSIONS--
zend_test
--ENV--
USE_ZEND_ALLOC=0
--SKIPIF--
<?php
if (getenv("ZEND_MM_DEBUG")) {
    die("skip zend_test.observe_opline_in_zendmm not compatible with ZEND_MM_DEBUG");
}
?>
--FILE--
<?php
class MagicSink {
    public function __call(string $name, array $args): int {
        return $args[0];
    }
}

class BasePlain {
    public int $x = 1;
}

class ChildHook extends BasePlain {
    public int $x {
        get => parent::$x::get() + 1;
        set(int $v) { parent::$x::set($v); }
    }
}

$m = new MagicSink();
$c = new ChildHook();
$c->x = 10;

ini_set('zend_test.observe_opline_in_zendmm', '1');
$c->x = $m->dyn($c->x);
$m->dyn($c->x = 41);
var_dump($c->x);
ini_set('zend_test.observe_opline_in_zendmm', '0');
echo "Done.\n";
?>
--EXPECT--
int(42)
Done.
