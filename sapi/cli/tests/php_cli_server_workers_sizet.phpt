--TEST--
PHP_CLI_SERVER_WORKERS beyond ssize_t
--SKIPIF--
<?php
include "skipif.inc";
if (PHP_OS_FAMILY === 'Windows') die("skip requires fork()");
if (PHP_SYS_SIZE >= PHP_INT_SIZE) die("skip size_t is not narrower than zend_long");
?>
--FILE--
<?php
$php = getenv('TEST_PHP_EXECUTABLE') ?: PHP_BINARY;

foreach (['2147483648', '4294967296', (string) PHP_INT_MAX] as $workers) {
    $proc = proc_open(
        [$php, '-n', '-S', 'localhost:0', '-t', __DIR__],
        [0 => ['pipe', 'r'], 1 => ['pipe', 'w'], 2 => ['redirect', 1]],
        $pipes,
        null,
        ['PHP_CLI_SERVER_WORKERS' => $workers],
    );
    stream_set_blocking($pipes[1], false);

    // Read until the server is up or has given up.
    $output = '';
    for ($i = 0; $i < 600; $i++) {
        usleep(50000);
        $output .= stream_get_contents($pipes[1]);
        if (!proc_get_status($proc)['running'] || str_contains($output, 'started')) {
            break;
        }
    }
    $output .= stream_get_contents($pipes[1]);
    proc_terminate($proc, 9);
    proc_close($proc);

    preg_match('/number of workers[^\n]*|Possible integer overflow[^\n]*|Development Server[^\n]*started/', $output, $m);
    echo "workers=$workers: ", $m[0] ?? 'no output', "\n";
}
?>
--EXPECTF--
workers=2147483648: number of workers must be between 2 and 2147483647
workers=4294967296: number of workers must be between 2 and 2147483647
workers=%d: number of workers must be between 2 and 2147483647
