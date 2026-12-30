--TEST--
Tracing JIT: call chain is saved when a later argument expression may throw
--DESCRIPTION--
zend_jit_needs_call_chain() walks the trace records that follow INIT_FCALL to
decide whether the pending call must be stored in EX(call). It has to ask
zend_may_throw() about the current trace opline (MOD here), but it asks about
the INIT_FCALL opline, which never throws. The MOD is then missed, EX(call) is
not synchronized and cleanup_unfinished_calls() doesn't release the already
sent argument when MOD throws. The object stays alive after unset() and is
reported as a memory leak in debug builds.
--EXTENSIONS--
opcache
--INI--
opcache.enable=1
opcache.enable_cli=1
opcache.file_update_protection=0
opcache.jit=tracing
opcache.jit_buffer_size=64M
opcache.jit_hot_func=1
opcache.jit_hot_loop=1
opcache.jit_hot_return=1
opcache.jit_hot_side_exit=1
zend.exception_ignore_args=1
--FILE--
<?php
class A {
    public function __destruct() {
        echo "destructed\n";
    }
}

function foo($a, $b) {
    return $b;
}

function test($obj, array $arr, $n) {
    $s = 0;
    for ($i = 0; $i < $n; $i++) {
        $s += foo($obj, $arr[$i] % $arr[$i + 1]);
    }
    return $s;
}

$arr = array_merge(array_fill(0, 90, 1), array_fill(0, 10, 0));
$obj = new A;
try {
    test($obj, $arr, 99);
} catch (DivisionByZeroError $e) {
    echo $e->getMessage(), "\n";
}
unset($e);
unset($obj);
echo "after unset\n";
?>
--EXPECT--
Modulo by zero
destructed
after unset
