--TEST--
UAF on EX(func) when freeing Closure::__invoke and internal trampolines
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
    public function __call(string $name, array $args): mixed {
        return $args[0];
    }
}

$m = new MagicSink();
$fn = static fn(int $v): int => $v;
$tc = new _ZendTestClass();

ini_set('zend_test.observe_opline_in_zendmm', '1');
var_dump($fn->__invoke(42));
var_dump($m->dyn($fn->{str_repeat('_', 2) . 'invoke'}(42)));
var_dump($m->dyn($tc->{str_repeat('t', 1) . 'est'}()));
var_dump($m->dyn(_ZendTestClass::{str_repeat('t', 1) . 'est'}()));
ini_set('zend_test.observe_opline_in_zendmm', '0');
echo "Done.\n";
?>
--EXPECT--
int(42)
int(42)
string(4) "test"
string(4) "test"
Done.
