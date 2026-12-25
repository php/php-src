--TEST--
OOM backtrace remains available to error_get_last() in shutdown functions
--INI--
memory_limit=16M
fatal_error_backtraces=On
zend.exception_ignore_args=On
display_errors=Off
log_errors=Off
--FILE--
<?php
register_shutdown_function(function () {
    $error = error_get_last();
    error_clear_last();
    var_dump($error['type'] === E_ERROR);
    var_dump(isset($error['trace']));
    if (isset($error['trace'])) {
        var_dump(array_column($error['trace'], 'function') === ['str_repeat', 'exhaustMemory', 'outer']);
        var_dump($error['trace'][0]['file'] === __FILE__);
    }
});

function exhaustMemory() {
    $data = [];
    while (true) {
        $data[] = str_repeat('x', 1024 * 1024);
    }
}

function outer() {
    exhaustMemory();
}

outer();
?>
--EXPECT--
bool(true)
bool(true)
bool(true)
bool(true)
