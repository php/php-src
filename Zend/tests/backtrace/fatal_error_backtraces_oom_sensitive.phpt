--TEST--
OOM backtraces preserve sensitive arguments in symbol-table, positional and variadic frames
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
    $trace = $error['trace'];
    var_dump(array_column($trace, 'function') === ['str_repeat', 'exhaustMemory', 'forward', 'outer']);
    foreach (array_slice($trace, 1) as $frame) {
        var_dump($frame['args'][0] instanceof SensitiveParameterValue);
        var_dump($frame['args'][0]->getValue()->value);
    }
});

function exhaustMemory(#[SensitiveParameter] object $payload) {
    get_defined_vars();
    $data = [];
    while (true) {
        $data[] = str_repeat('x', 1024 * 1024);
    }
}

function forward(#[SensitiveParameter] object $payload) {
    exhaustMemory($payload);
}

function outer(#[SensitiveParameter] ...$payload) {
    forward($payload[0]);
}

outer((object) ['value' => 'retained']);
?>
--EXPECT--
bool(true)
bool(true)
string(8) "retained"
bool(true)
string(8) "retained"
bool(true)
string(8) "retained"
