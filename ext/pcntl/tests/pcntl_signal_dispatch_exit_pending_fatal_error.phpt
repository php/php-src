--TEST--
pcntl_signal_dispatch(): a fatal error in a handler replaces the pending exit()
--EXTENSIONS--
pcntl
posix
zend_test
--FILE--
<?php

pcntl_async_signals(true);

pcntl_signal(SIGUSR1, function () {
    /* Signals are blocked while the handlers run, so this one is delivered
     * when the dispatcher returns. It is dispatched at the next interrupt
     * check, which is the one that follows the call to exit(). */
    posix_kill(posix_getpid(), SIGUSR2);
});

pcntl_signal(SIGUSR2, function () {
    echo "Second handler\n";
    /* Fatal error that unwinds the stack */
    zend_test_error_unwind(E_ERROR, 'test error');
    echo "Not reached (second handler)\n";
});

register_shutdown_function(function () {
    echo "Shutdown\n";
});

posix_kill(posix_getpid(), SIGUSR1);
exit("Exit\n");

?>
--EXPECTF--
Exit
Second handler

Fatal error: test error in %s on line %d
Shutdown
