--TEST--
GH-26580 (array_intersect_*() and array_unique() modify the argument while user code holds a reference to it)
--INI--
zend.exception_ignore_args=0
--FILE--
<?php
class Str
{
    public function __construct(private string $value) {}

    public function __toString(): string
    {
        global $seen;
        $seen[] = debug_backtrace()[1]['args'][0];
        return $this->value;
    }
}

// The exception thrown by the conversion holds the argument.
$a = [new stdClass, 1];
try {
    array_intersect_uassoc($a + [], [null], fn($x, $y) => 0);
} catch (Error $e) {
    echo $e->getMessage(), "\n";
    var_dump(count($e->getTrace()[0]['args'][0]));
}

// The callback keeps the argument, but only after it was sorted.
$a = ['x' => new stdClass, 'y' => 1, 'z' => 2];
$seen = [];
$result = array_intersect_ukey($a + [], ['x' => 1, 'z' => 1], function ($x, $y) use (&$seen) {
    if ($x === $y) {
        $seen[] = debug_backtrace()[1]['args'][0];
    }
    return $x <=> $y;
});
var_dump(array_keys($result) === ['x', 'z'], array_map('count', $seen) === [3, 3]);

// Packed and hash arrays in array_unique().
foreach ([[], ['key' => 'c']] as $extra) {
    $a = [new Str('a'), new Str('a'), new Str('b')] + $extra;
    $seen = [];
    $result = array_unique($a + [], SORT_STRING | SORT_FLAG_CASE);
    var_dump(array_keys($result) === [0, 2, ...array_keys($extra)]);
    var_dump(array_unique(array_map('count', $seen)) === [count($a)]);
}
?>
--EXPECT--
Object of class stdClass could not be converted to string
int(2)
bool(true)
bool(true)
bool(true)
bool(true)
bool(true)
bool(true)
