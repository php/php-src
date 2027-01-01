--TEST--
Tracing JIT: a recording suspended by a fiber switch doesn't prevent tracing in the fiber
--EXTENSIONS--
opcache
--SKIPIF--
<?php
// Traces compiled by the first run would not start again on a repeat.
if (getenv('SKIP_REPEAT')) die("skip Not repeatable");
?>
--INI--
opcache.enable=1
opcache.enable_cli=1
opcache.file_update_protection=0
opcache.jit=tracing
opcache.jit_buffer_size=16M
opcache.jit_hot_loop=1
opcache.jit_debug=0x1000
--FILE--
<?php
function bench() {
    $s = 0;
    for ($i = 0; $i < 100; $i++) {
        $s += $i;
    }
    return $s;
}

$fiber = new Fiber(function () {
    Fiber::suspend();
    return bench();
});

$fiber->start();
do {
    // The recording that starts here is suspended in Fiber::resume() until
    // bench() returns. bench()'s loop must still be traced.
    $fiber->resume();
} while (!$fiber->isTerminated());

var_dump($fiber->getReturn());
?>
--EXPECTF--
%A---- TRACE %d start (loop) $main() %sfiber_trace_switch_001.php:%d
%A---- TRACE %d start (loop) bench() %sfiber_trace_switch_001.php:%d
%Aint(4950)
