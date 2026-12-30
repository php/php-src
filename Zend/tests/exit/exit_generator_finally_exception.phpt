--TEST--
exit() is not discarded by an exception thrown by the finally block of a generator destroyed during unwinding
--FILE--
<?php

function gen() {
    try {
        yield 1;
    } finally {
        throw new Exception('from finally');
    }
}

function test() {
    $gen = gen();
    $gen->current();
    exit("Exit\n");
}

register_shutdown_function(function () {
    echo "Shutdown\n";
});

try {
    test();
} catch (Exception $e) {
    echo "Not reached (catch): ", $e->getMessage(), "\n";
}

echo "Not reached (main)\n";

?>
--EXPECT--
Exit
Shutdown
