--TEST--
OOM backtrace arguments remain valid after unwinding and clearing the last error
--INI--
memory_limit=16M
fatal_error_backtraces=On
zend.exception_ignore_args=Off
display_errors=Off
log_errors=Off
--FILE--
<?php
register_shutdown_function(function () {
    $error = error_get_last();
    error_clear_last();
    gc_collect_cycles();
    var_dump(isset($error['trace']));
    if (isset($error['trace'])) {
        $trace = $error['trace'];
        var_dump(array_column($trace, 'function') === ['str_repeat', 'exhaustMemory', 'outer']);
        var_dump($trace[1]['args'][0] === $trace[2]['args'][0]);
        var_dump($trace[1]['args'][0]->value);
    }
});

function exhaustMemory(object $payload) {
    $data = [];
    while (true) {
        $data[] = str_repeat('x', 1024 * 1024);
    }
}

function outer(object $payload) {
    exhaustMemory($payload);
}

outer((object) ['value' => 'retained']);
?>
--EXPECT--
bool(true)
bool(true)
bool(true)
string(8) "retained"
