--TEST--
pcntl_signal_dispatch(): a handler exception does not replace a pending exit()
--EXTENSIONS--
pcntl
posix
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
    throw new Exception('from second handler');
});

register_shutdown_function(function () {
    echo "Shutdown\n";
});

try {
    posix_kill(posix_getpid(), SIGUSR1);
    exit("Exit\n");
} catch (Exception $e) {
    echo "Not reached (catch): ", $e->getMessage(), "\n";
}

echo "Not reached (main)\n";

?>
--EXPECT--
Exit
Second handler
Shutdown
