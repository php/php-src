--TEST--
JIT ASSIGN_OBJ: lossy bool coercion deprecation converted to an exception
--INI--
opcache.enable=1
opcache.enable_cli=1
opcache.file_update_protection=0
opcache.jit_buffer_size=1M
opcache.jit=tracing
opcache.jit_hot_loop=1
opcache.jit_hot_func=1
opcache.jit_hot_return=1
opcache.jit_hot_side_exit=1
--FILE--
<?php
set_error_handler(function ($errno, $errstr) {
    throw new Exception($errstr);
});

class Test {
    public bool $b = false;
    public int $i = 0;
    public string $s = '';
}

/* The object is not used after the assignment, so it must not be eliminated as dead code. */
function assign_bool() {
    $test = new Test;
    $test->b = 2;
}
function assign_int() {
    $test = new Test;
    $test->i = true;
}
function assign_string() {
    $test = new Test;
    $test->s = false;
}

/* The values are allowed until the last one. */
function assign_in_loop(Test $test, array $values) {
    foreach ($values as $value) {
        $test->b = $value;
    }
}

foreach (['assign_bool', 'assign_int', 'assign_string'] as $function) {
    try {
        $function();
    } catch (Exception $e) {
        echo $e::class, ': ', $e->getMessage(), PHP_EOL;
    }
}

$test = new Test;
try {
    assign_in_loop($test, [0, 1, 0, 1, 0, 1, 2]);
} catch (Exception $e) {
    echo $e::class, ': ', $e->getMessage(), PHP_EOL;
}
var_dump($test->b);
?>
--EXPECT--
Exception: Implicit conversion from int 2 to bool
Exception: Implicit conversion from true to int
Exception: Implicit conversion from false to string
Exception: Implicit conversion from int 2 to bool
bool(true)
