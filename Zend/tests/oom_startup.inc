<?php

/* Runs $code once for each of the first 50 allocations of a request, with that
 * allocation failing. Yields the number of the allocation and the output. This
 * covers zend_activate() and the RINIT functions that come first. It stops early
 * when $code itself is reached. */
function oom_at_startup(string $code): Generator
{
    $env = [
        'USE_ZEND_ALLOC' => '0',
        'USE_TRACKED_ALLOC' => '1',
        'ZEND_MM_MAX_ALLOCS_FROM_STARTUP' => '1',
    ] + getenv();

    for ($n = 1; $n <= 50; $n++) {
        $process = proc_open(
            [PHP_BINARY, '-n', '-d', 'fatal_error_backtraces=Off', '-r', $code],
            [1 => ['pipe', 'w'], 2 => ['redirect', 1]],
            $pipes,
            null,
            ['ZEND_MM_MAX_ALLOCS' => (string) $n] + $env,
        );
        $output = trim(stream_get_contents($pipes[1]));
        $status = proc_close($process);

        if ($status === 0) {
            echo "Allocation $n: the request did not fail\n$output\n\n";
            return;
        }
        if (str_contains($output, ' in Command line code on line ')) {
            return;
        }

        yield $n => $output;
    }
}
