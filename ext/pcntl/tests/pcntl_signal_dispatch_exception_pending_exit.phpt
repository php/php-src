--TEST--
pcntl_signal_dispatch(): exit() in a handler replaces the pending exception
--EXTENSIONS--
pcntl
zend_test
--FILE--
<?php

pcntl_async_signals(true);

pcntl_signal(SIGUSR1, function () {
    exit("Exit\n");
});

register_shutdown_function(function () {
    echo "Shutdown\n";
});

try {
    zend_test_raise_and_throw(SIGUSR1);
} catch (Exception $e) {
    echo "Not reached (catch): ", $e->getMessage(), "\n";
}

echo "Not reached (main)\n";

?>
--EXPECT--
Exit
Shutdown
