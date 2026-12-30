--TEST--
pcntl_signal_dispatch(): a handler exception does not replace a pending fatal error
--EXTENSIONS--
pcntl
posix
zend_test
--FILE--
<?php

pcntl_signal(SIGUSR1, function () {
    /* Fatal error that unwinds the stack */
    zend_test_error_unwind(E_ERROR, 'test error');
    echo "Not reached (first handler)\n";
});

pcntl_signal(SIGUSR2, function () {
    throw new Exception('from second handler');
});

/* Queue both signals. Nothing is dispatched yet, as async signals are off. */
posix_kill(posix_getpid(), SIGUSR1);
posix_kill(posix_getpid(), SIGUSR2);

pcntl_async_signals(true);

try {
    /* The first handler triggers the fatal error. The second signal is put
     * back in the queue, and is dispatched again while the fatal error is
     * pending. */
    pcntl_signal_dispatch();
    echo "Not reached (after dispatch)\n";
} catch (Exception $e) {
    echo "Not reached (catch): ", $e->getMessage(), "\n";
}

echo "Not reached (main)\n";

?>
--EXPECTF--
Fatal error: test error in %s on line %d
