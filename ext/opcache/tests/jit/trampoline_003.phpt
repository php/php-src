--TEST--
JIT Trampoline 003: internal trampoline call with an inlined user call in its arguments
--INI--
opcache.enable=1
opcache.enable_cli=1
opcache.jit=tracing
--EXTENSIONS--
opcache
zend_test
--FILE--
<?php
function f($x) {
    return $x + 1;
}
function test() {
    $obj = new _ZendTestClass();
    $r = "";
    for ($i = 0; $i < 5; $i++) {
        $r .= $obj->test(f($i), 2, 3, 4, 5, 6, 7, 8);
    }
    var_dump($r);
}
test();
?>
--EXPECT--
string(20) "testtesttesttesttest"
