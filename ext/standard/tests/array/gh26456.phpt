--TEST--
GH-26456 (array_splice() skips elements during foreach by reference)
--CREDITS--
tilaven
--FILE--
<?php
function run(string $label, array $a, string $at, callable $splice): void {
    $seen = '';
    foreach ($a as &$v) {
        $seen .= $v;
        if ($v === $at) {
            $splice($a);
        }
    }
    echo $label, ': ', $seen, PHP_EOL;
}

$arrays = [
    'packed' => ['a', 'b', 'c', 'd', 'e', 'f'],
    'hash' => ['p' => 'a', 'q' => 'b', 'r' => 'c', 's' => 'd', 't' => 'e', 'u' => 'f'],
];

foreach ($arrays as $type => $a) {
    $keys = array_keys($a);
    run("$type, removed", $a, 'b', function (array &$a) {
        array_splice($a, 0, 3);
    });
    run("$type, removed, result used", $a, 'b', function (array &$a) {
        $removed = array_splice($a, 0, 3);
    });
    run("$type, replaced", $a, 'b', function (array &$a) {
        array_splice($a, 0, 3, ['X', 'Y', 'Z']);
    });
    run("$type, replaced, result used", $a, 'b', function (array &$a) {
        $removed = array_splice($a, 0, 3, ['X', 'Y', 'Z']);
    });
    run("$type, end replaced", $a, 'e', function (array &$a) {
        array_splice($a, -1, 1, ['X']);
    });
    run("$type, inserted before", $a, 'b', function (array &$a) {
        array_splice($a, 0, 0, ['X', 'Y']);
    });
    run("$type, holes, inserted before", $a, 'a', function (array &$a) use ($keys) {
        unset($a[$keys[3]]);
        array_splice($a, 0, 0, ['X', 'Y']);
    });
    run("$type, appended", $a, 'f', function (array &$a) {
        array_splice($a, 6, 0, ['X', 'Y']);
    });
    run("$type, holes", $a, 'c', function (array &$a) use ($keys) {
        unset($a[$keys[0]], $a[$keys[3]]);
        array_splice($a, -1, 1);
    });
}
?>
--EXPECT--
packed, removed: abdef
packed, removed, result used: abdef
packed, replaced: abdef
packed, replaced, result used: abdef
packed, end replaced: abcde
packed, inserted before: abcdef
packed, holes, inserted before: abcef
packed, appended: abcdefXY
packed, holes: abce
hash, removed: abdef
hash, removed, result used: abdef
hash, replaced: abdef
hash, replaced, result used: abdef
hash, end replaced: abcde
hash, inserted before: abcdef
hash, holes, inserted before: abcef
hash, appended: abcdefXY
hash, holes: abce
