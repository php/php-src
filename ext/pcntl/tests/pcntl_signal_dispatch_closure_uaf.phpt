--TEST--
pcntl_signal_dispatch() keeps deprecated closure handler alive when replaced in error handler
--EXTENSIONS--
pcntl
posix
--FILE--
<?php
set_error_handler(function ($errno, $errstr) {
    pcntl_signal(SIGUSR1, SIG_DFL);
    return true;
});

$x = str_repeat('A', 64);
pcntl_signal(SIGUSR1, #[Deprecated] function ($signo) use ($x) {
    echo "called:$signo:" . strlen($x) . "\n";
});
unset($x);

posix_kill(posix_getpid(), SIGUSR1);
pcntl_signal_dispatch();
var_dump(pcntl_signal_get_handler(SIGUSR1) === SIG_DFL);
echo "done\n";
?>
--EXPECTF--
called:%d:64
bool(true)
done
