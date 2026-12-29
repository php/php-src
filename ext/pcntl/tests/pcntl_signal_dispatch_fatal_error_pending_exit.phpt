--TEST--
pcntl_signal_dispatch(): exit() in a handler does not replace a pending fatal error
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
    echo "Second handler\n";
    exit(0);
});

register_shutdown_function(function () {
    echo "Shutdown: ", error_get_last()['message'] ?? 'no error', "\n";
});

/* Queue both signals. Nothing is dispatched yet, as async signals are off. */
posix_kill(posix_getpid(), SIGUSR1);
posix_kill(posix_getpid(), SIGUSR2);

pcntl_async_signals(true);

/* The first handler triggers the fatal error. The second signal is put back in
 * the queue, and is dispatched again while the fatal error is pending. */
pcntl_signal_dispatch();

echo "Not reached (main)\n";

?>
--EXPECTF--
Second handler

Fatal error: test error in %s on line %d
Shutdown: test error
