--TEST--
array_transpose(): result is identical to the nested foreach definition
--FILE--
<?php

function reference(array $array): array
{
    $result = [];
    foreach ($array as $rowKey => $row) {
        foreach ($row as $columnKey => $value) {
            $result[$columnKey][$rowKey] = $value;
        }
    }
    return $result;
}

$holey = [1, 2, 3];
unset($holey[1]);

$cases = [
    'rectangular list of lists' => [[1, 2, 3], [4, 5, 6]],
    'list with a holey row' => [$holey, [4, 5, 6]],
    'holey outer list' => (function () { $a = [[1], [2], [3]]; unset($a[1]); return $a; })(),
    'outer list not starting at 0' => [5 => [1, 2], 6 => [3, 4]],
    'rows of different lengths' => [[1, 2, 3], [4], [5, 6]],
    'first row empty' => [[], [1, 2], [3]],
    'database rows' => [['id' => 1, 'name' => 'a'], ['id' => 2, 'name' => 'b']],
    'database rows, keys in another order' => [['id' => 1, 'name' => 'a'], ['name' => 'b', 'id' => 2]],
    'mixed int and string keys' => ['x' => [0 => 'a', 'k' => 'b'], 7 => ['k' => 'c', 0 => 'd']],
    'numeric-string keys' => [['10' => 'a'], ['10' => 'b', '11' => 'c']],
    'nested arrays as values' => [[[1], [2]], [[3], [4]]],
];

foreach ($cases as $name => $input) {
    $same = array_transpose($input) === reference($input);
    echo $name, ': ', $same ? 'same' : 'DIFFERENT', "\n";
}

?>
--EXPECT--
rectangular list of lists: same
list with a holey row: same
holey outer list: same
outer list not starting at 0: same
rows of different lengths: same
first row empty: same
database rows: same
database rows, keys in another order: same
mixed int and string keys: same
numeric-string keys: same
nested arrays as values: same
