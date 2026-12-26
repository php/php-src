--TEST--
stream_select() with a zero timeout does not sleep when no pipe is ready
--SKIPIF--
<?php
if (PHP_OS_FAMILY !== 'Windows') die('skip this test is for Windows platforms only');
?>
--FILE--
<?php
$process = proc_open(
    [getenv('TEST_PHP_EXECUTABLE'), '-n', '-r', 'fgets(STDIN);'],
    [['pipe', 'r'], ['pipe', 'w']],
    $pipes
);

$start = hrtime(true);
for ($i = 0; $i < 100; $i++) {
    usleep(100);
}
$sleep = hrtime(true) - $start;

$start = hrtime(true);
for ($i = 0; $i < 100; $i++) {
    $read = [$pipes[1]];
    $write = $except = null;
    $result = stream_select($read, $write, $except, 0);
}
$select = hrtime(true) - $start;

var_dump($result);
var_dump($select < $sleep / 2);

/* A positive timeout still waits. */
$read = [$pipes[1]];
$write = $except = null;
$start = hrtime(true);
var_dump(stream_select($read, $write, $except, 0, 200000));
var_dump(hrtime(true) - $start > 100e6);

fclose($pipes[0]);
proc_close($process);
?>
--EXPECT--
int(0)
bool(true)
int(0)
bool(true)
