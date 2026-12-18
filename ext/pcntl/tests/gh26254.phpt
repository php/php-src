--TEST--
GH-26254 (finally block is skipped when a VM interrupt throws at FAST_CALL or try/finally unwind)
--EXTENSIONS--
pcntl
posix
--FILE--
<?php
pcntl_async_signals(true);

$ranFinally = false;
pcntl_signal(SIGUSR1, function () {
    posix_kill(getmypid(), SIGUSR2);
});
pcntl_signal(SIGUSR2, function () {
    throw new RuntimeException('sig2-on-fast-call');
});

try {
    try {
        posix_kill(getmypid(), SIGUSR1);
    } finally {
        $ranFinally = true;
    }
} catch (RuntimeException $e) {
    echo 'Fall through: ranFinally=', var_export($ranFinally, true), ', caught=', $e->getMessage(), "\n";
}

$ranFinally = false;
pcntl_signal(SIGUSR1, function () {
    posix_kill(getmypid(), SIGUSR2);
    throw new RuntimeException('sig1-from-try');
});
pcntl_signal(SIGUSR2, function () {
    throw new RuntimeException('sig2-on-unwind');
});

try {
    try {
        posix_kill(getmypid(), SIGUSR1);
    } finally {
        $ranFinally = true;
    }
} catch (RuntimeException $e) {
    echo 'Unwind: ranFinally=', var_export($ranFinally, true), ', caught=', $e->getMessage(),
        ', previous=', $e->getPrevious()?->getMessage(), "\n";
}
?>
--EXPECT--
Fall through: ranFinally=true, caught=sig2-on-fast-call
Unwind: ranFinally=true, caught=sig2-on-unwind, previous=sig1-from-try
