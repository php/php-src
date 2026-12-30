--TEST--
array_sum() and array_product() do not discard the graceful exit of a fiber destroyed while suspended in an error handler
--FILE--
<?php

set_error_handler(function (int $errno, string $errstr) {
    echo "Error handler: $errstr\n";
    Fiber::suspend();
    echo "Not reached (error handler)\n";
});

foreach (['array_sum', 'array_product'] as $function) {
    echo "-- $function\n";

    $fiber = new Fiber(function () use ($function) {
        try {
            var_dump($function([1, "5 apples"]));
            echo "Not reached (try)\n";
        } finally {
            echo "Finally\n";
        }
        echo "Not reached (fiber)\n";
    });
    $fiber->start();

    unset($fiber); // Destroy fiber object, unwinding it with a graceful exit.
}

echo "Done\n";

?>
--EXPECT--
-- array_sum
Error handler: A non-numeric value encountered
Finally
-- array_product
Error handler: A non-numeric value encountered
Finally
Done
