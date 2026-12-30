--TEST--
highlight_string() does not discard the graceful exit of a fiber destroyed while suspended in an output handler
--FILE--
<?php

$fiber = new Fiber(function () {
    /* Collects the output of highlight_string() */
    ob_start();

    ob_start(function (string $buffer) {
        static $suspended = false;
        if (!$suspended) {
            $suspended = true;
            Fiber::suspend();
        }
        return $buffer;
    }, 1);

    try {
        highlight_string('<?php 1;');
    } finally {
        ob_end_clean();
        ob_end_clean();
        echo "Finally\n";
    }
    echo "Not reached (fiber)\n";
});
$fiber->start();

unset($fiber); // Destroy fiber object, unwinding it with a graceful exit.

echo "Done\n";

?>
--EXPECT--
Finally
Done
