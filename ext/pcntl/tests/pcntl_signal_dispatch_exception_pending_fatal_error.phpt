--TEST--
pcntl_signal_dispatch(): a fatal error in a handler replaces the pending exception
--EXTENSIONS--
pcntl
zend_test
--FILE--
<?php

pcntl_async_signals(true);

pcntl_signal(SIGUSR1, function () {
    echo "Handler\n";
    /* Fatal error that unwinds the stack */
    zend_test_error_unwind(E_ERROR, 'test error');
    echo "Not reached (handler)\n";
});

register_shutdown_function(function () {
    echo "Shutdown\n";
});

try {
    zend_test_raise_and_throw(SIGUSR1);
} catch (Throwable $e) {
    echo "Not reached (catch): ", $e->getMessage(), "\n";
}

echo "Not reached (main)\n";

?>
--EXPECTF--
Handler

Fatal error: test error in %s on line %d
Shutdown
