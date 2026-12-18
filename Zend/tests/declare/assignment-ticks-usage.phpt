--TEST--
Assignment should trigger ticks for use in pcntl
--EXTENSIONS--
pcntl
posix
--CREDITS--
Calif.io
--FILE--
<?php

declare(ticks=1);

$pid = pcntl_fork();
if ($pid === -1) {
	die('could not fork');
} else if ($pid) {
	// In parent
	sleep(3);
	posix_kill($pid, SIGINT);
} else {
	// In child
	pcntl_async_signals(false);
	pcntl_signal(SIGALRM, static function (): never {
		echo "signal-handled\n";
		exit(0);
	});
	pcntl_alarm(1);

	while (true) {
		$value = 1;
	}
}
?>
--EXPECT--
signal-handled
