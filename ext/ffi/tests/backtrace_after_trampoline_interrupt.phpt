--TEST--
debug_backtrace() in a VM interrupt handled right after an FFI call
--EXTENSIONS--
ffi
pcntl
--INI--
ffi.enable=1
--FILE--
<?php
pcntl_async_signals(true);
pcntl_signal(SIGUSR1, function () {
    echo "signal\n";
    foreach (debug_backtrace(DEBUG_BACKTRACE_IGNORE_ARGS) as $frame) {
        if (isset($frame['line'])) {
            echo $frame['line'], "\n";
        }
    }
});

$libc = FFI::cdef('int raise(int sig);');
var_dump($libc->raise(SIGUSR1));
?>
--EXPECT--
signal
13
int(0)
