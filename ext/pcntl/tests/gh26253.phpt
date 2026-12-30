--TEST--
GH-26253 (pcntl_interrupt_function() dispatches pending signals even when pcntl_async_signals() is false)
--EXTENSIONS--
pcntl
posix
--FILE--
<?php
pcntl_async_signals(true);

pcntl_signal(SIGUSR1, function () {
    echo "SIGUSR1\n";
    /* Blocked while the queue is dispatched, delivered when the mask is restored */
    posix_kill(posix_getpid(), SIGUSR2);
});
pcntl_signal(SIGUSR2, function () {
    echo "SIGUSR2, async: ";
    var_dump(pcntl_async_signals());
});

posix_kill(posix_getpid(), SIGUSR1);
var_dump(pcntl_async_signals(false));
echo "Async signals disabled\n";
pcntl_signal_dispatch();
echo "Done\n";
?>
--EXPECT--
SIGUSR1
bool(true)
Async signals disabled
SIGUSR2, async: bool(false)
Done
