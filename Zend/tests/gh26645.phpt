--TEST--
GH-26645 (Delayed OOM raised before init_executor() is only reported when the script ends)
--FILE--
<?php
require __DIR__ . '/oom_startup.inc';

$n = 0;
foreach (oom_at_startup('$f = fopen("php://memory", "r"); echo "still running\n";') as $n => $output) {
    if (str_contains($output, 'still running')) {
        echo "Allocation $n:\n$output\n\n";
    }
}
var_dump($n > 0);
?>
--EXPECT--
bool(true)
