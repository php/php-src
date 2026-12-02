--TEST--
JIT Trampoline 004: internal trampoline call with nested inlined user calls in its arguments
--INI--
opcache.enable=1
opcache.enable_cli=1
opcache.jit=tracing
--EXTENSIONS--
opcache
zend_test
--FILE--
<?php
function h($x) {
    return $x + 1;
}
function g($x) {
    return $x + 1;
}
function f($x) {
    return h($x) + 1;
}
function test() {
    $obj = new _ZendTestClass();
    $r = "";
    for ($i = 0; $i < 5; $i++) {
        $r .= $obj->test(f(g($i)), 7);
    }
    var_dump($r);
}
test();
?>
--EXPECT--
string(20) "testtesttesttesttest"
