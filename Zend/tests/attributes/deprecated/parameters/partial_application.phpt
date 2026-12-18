--TEST--
Partial application preserves skipped by-reference parameters
--FILE--
<?php
function f($text, #[Deprecated] &$old = null, $end = '.') {
    $old = 'updated';
    echo $text, $end, "\n";
}
set_error_handler(static function ($level, $message) { echo "$message\n"; });
f(?, end: '!')('first');
$rest = f('next', ...);
$rest(end: '?');
$rest($old);
var_dump($old);
?>
--EXPECT--
first!
next?
f(): Passing argument #2 ($old) is deprecated
next.
string(7) "updated"
