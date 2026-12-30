--TEST--
exit() is not discarded by an exception thrown by a fiber destroyed during unwinding
--FILE--
<?php

function test() {
    $fiber = new Fiber(function () {
        try {
            Fiber::suspend();
        } finally {
            echo "Finally\n";
            throw new Exception('from finally');
        }
    });
    $fiber->start();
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
Finally
Shutdown
