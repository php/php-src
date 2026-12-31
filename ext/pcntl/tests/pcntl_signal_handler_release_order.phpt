--TEST--
pcntl_signal(): destructor of a replaced handler uses the signal table
--EXTENSIONS--
pcntl
posix
--FILE--
<?php
class Handler {
    public function __construct(private string $name, private ?Closure $onDestruct = null) {}
    public function __invoke() {
        echo "Handled by $this->name\n";
    }
    public function __destruct() {
        if ($this->onDestruct) {
            ($this->onDestruct)();
        }
    }
}

function dispatch() {
    posix_kill(posix_getpid(), SIGUSR1);
    pcntl_signal_dispatch();
}

echo "Read:\n";
pcntl_signal(SIGUSR1, new Handler('old', fn() => pcntl_signal_get_handler(SIGUSR1)()));
pcntl_signal(SIGUSR1, new Handler('new'));
dispatch();

echo "Replace:\n";
pcntl_signal(SIGUSR1, new Handler('old', fn() => pcntl_signal(SIGUSR1, new Handler('destructor'))));
pcntl_signal(SIGUSR1, new Handler('new'));
dispatch();

echo "Replace while ignoring the signal:\n";
pcntl_signal(SIGUSR1, new Handler('old', fn() => pcntl_signal(SIGUSR1, new Handler('destructor'))));
pcntl_signal(SIGUSR1, SIG_IGN);
dispatch();
?>
--EXPECT--
Read:
Handled by new
Handled by new
Replace:
Handled by destructor
Replace while ignoring the signal:
Handled by destructor
