--TEST--
preg_replace() and friends with a limit beyond size_t
--SKIPIF--
<?php if (PHP_INT_SIZE < 8) die("skip 64-bit integers only"); ?>
--FILE--
<?php
$limits = [
    '2**32 - 1' => 2**32 - 1,
    '2**32' => 2**32,
    '2**32 + 1' => 2**32 + 1,
    'PHP_INT_MAX' => PHP_INT_MAX,
    '-(2**32) + 1' => -(2**32) + 1,
    '-(2**32)' => -(2**32),
    '-(2**32) - 1' => -(2**32) - 1,
    'PHP_INT_MIN' => PHP_INT_MIN,
];
$callback = fn($m) => 'b';

foreach ($limits as $label => $limit) {
    echo "preg_replace('/a/', 'b', 'aaa', $label): ", preg_replace('/a/', 'b', 'aaa', $limit, $count), ", $count\n";
    echo "preg_filter('/a/', 'b', 'aaa', $label): ", preg_filter('/a/', 'b', 'aaa', $limit, $count), ", $count\n";
    echo "preg_replace_callback('/a/', \$callback, 'aaa', $label): ", preg_replace_callback('/a/', $callback, 'aaa', $limit, $count), ", $count\n";
    echo "preg_replace_callback_array(['/a/' => \$callback], 'aaa', $label): ", preg_replace_callback_array(['/a/' => $callback], 'aaa', $limit, $count), ", $count\n";
}
?>
--EXPECT--
preg_replace('/a/', 'b', 'aaa', 2**32 - 1): bbb, 3
preg_filter('/a/', 'b', 'aaa', 2**32 - 1): bbb, 3
preg_replace_callback('/a/', $callback, 'aaa', 2**32 - 1): bbb, 3
preg_replace_callback_array(['/a/' => $callback], 'aaa', 2**32 - 1): bbb, 3
preg_replace('/a/', 'b', 'aaa', 2**32): bbb, 3
preg_filter('/a/', 'b', 'aaa', 2**32): bbb, 3
preg_replace_callback('/a/', $callback, 'aaa', 2**32): bbb, 3
preg_replace_callback_array(['/a/' => $callback], 'aaa', 2**32): bbb, 3
preg_replace('/a/', 'b', 'aaa', 2**32 + 1): bbb, 3
preg_filter('/a/', 'b', 'aaa', 2**32 + 1): bbb, 3
preg_replace_callback('/a/', $callback, 'aaa', 2**32 + 1): bbb, 3
preg_replace_callback_array(['/a/' => $callback], 'aaa', 2**32 + 1): bbb, 3
preg_replace('/a/', 'b', 'aaa', PHP_INT_MAX): bbb, 3
preg_filter('/a/', 'b', 'aaa', PHP_INT_MAX): bbb, 3
preg_replace_callback('/a/', $callback, 'aaa', PHP_INT_MAX): bbb, 3
preg_replace_callback_array(['/a/' => $callback], 'aaa', PHP_INT_MAX): bbb, 3
preg_replace('/a/', 'b', 'aaa', -(2**32) + 1): bbb, 3
preg_filter('/a/', 'b', 'aaa', -(2**32) + 1): bbb, 3
preg_replace_callback('/a/', $callback, 'aaa', -(2**32) + 1): bbb, 3
preg_replace_callback_array(['/a/' => $callback], 'aaa', -(2**32) + 1): bbb, 3
preg_replace('/a/', 'b', 'aaa', -(2**32)): bbb, 3
preg_filter('/a/', 'b', 'aaa', -(2**32)): bbb, 3
preg_replace_callback('/a/', $callback, 'aaa', -(2**32)): bbb, 3
preg_replace_callback_array(['/a/' => $callback], 'aaa', -(2**32)): bbb, 3
preg_replace('/a/', 'b', 'aaa', -(2**32) - 1): bbb, 3
preg_filter('/a/', 'b', 'aaa', -(2**32) - 1): bbb, 3
preg_replace_callback('/a/', $callback, 'aaa', -(2**32) - 1): bbb, 3
preg_replace_callback_array(['/a/' => $callback], 'aaa', -(2**32) - 1): bbb, 3
preg_replace('/a/', 'b', 'aaa', PHP_INT_MIN): bbb, 3
preg_filter('/a/', 'b', 'aaa', PHP_INT_MIN): bbb, 3
preg_replace_callback('/a/', $callback, 'aaa', PHP_INT_MIN): bbb, 3
preg_replace_callback_array(['/a/' => $callback], 'aaa', PHP_INT_MIN): bbb, 3
