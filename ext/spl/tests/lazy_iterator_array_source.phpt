--TEST--
LazyIterator: packed arrays, hashes and arrays with holes as sources, nested lazy iterators
--FILE--
<?php

$packed = [10, 20, 30, 40, 50];
$holes = $packed;
unset($holes[0], $holes[2]);
$hash = ['a' => 1, 5 => 2, 'c' => 3, 4];
$hashHoles = $hash;
unset($hashHoles['a'], $hashHoles['c']);
$value = 30;
$refs = [10, 20, &$value];

$sources = ['empty' => [], 'packed' => $packed, 'holes' => $holes, 'hash' => $hash, 'hash with holes' => $hashHoles, 'references' => $refs];

foreach ($sources as $name => $source) {
    echo "-- $name\n";
    echo json_encode(iterator_to_array(iterator_map($source, fn ($x) => $x + 1))), "\n";
    echo json_encode(iterator_to_array(iterator_filter($source, fn ($k) => $k !== 1, ARRAY_FILTER_USE_KEY))), "\n";
    echo json_encode(iterator_to_array(iterator_keys($source))), "\n";
    echo json_encode(iterator_to_array(iterator_values($source))), "\n";
    for ($offset = 0; $offset <= count($source) + 1; $offset++) {
        $expected = array_slice($source, $offset, 2, true);
        $actual = iterator_to_array(iterator_slice($source, $offset, 2));
        if ($expected !== $actual) {
            echo "slice($offset, 2): ", json_encode($actual), " instead of ", json_encode($expected), "\n";
        }
        $expected = array_slice($source, $offset, null, true);
        $actual = iterator_to_array(iterator_slice(iterator_slice($source, 0), $offset));
        if ($expected !== $actual) {
            echo "nested slice($offset): ", json_encode($actual), " instead of ", json_encode($expected), "\n";
        }
    }
}

echo "-- nested\n";
$inner = iterator_filter($packed, fn ($x) => $x !== 30);
$outer = iterator_map($inner, fn ($x) => $x * 2);
var_dump($outer->current(), $inner->current());
$outer->next();
var_dump($outer->key(), $outer->current(), $inner->key(), $inner->current());
echo json_encode(iterator_to_array(iterator_values(iterator_keys(iterator_slice($hash, 1, 2))))), "\n";

$inner = iterator_values($packed);
$inner->next();
try {
    iterator_to_array(iterator_map($inner, fn ($x) => $x));
} catch (Exception $e) {
    echo $e->getMessage(), "\n";
}

function keys() { yield null => 1; yield [1] => 2; }
foreach (iterator_map(iterator_filter(keys()), fn ($x) => $x) as $key => $value) {
    echo json_encode($key), ' => ', $value, "\n";
}

?>
--EXPECT--
-- empty
[]
[]
[]
[]
-- packed
[11,21,31,41,51]
{"0":10,"2":30,"3":40,"4":50}
[0,1,2,3,4]
[10,20,30,40,50]
-- holes
{"1":21,"3":41,"4":51}
{"3":40,"4":50}
[1,3,4]
[20,40,50]
-- hash
{"a":2,"5":3,"c":4,"6":5}
{"a":1,"5":2,"c":3,"6":4}
["a",5,"c",6]
[1,2,3,4]
-- hash with holes
{"5":3,"6":5}
{"5":2,"6":4}
[5,6]
[2,4]
-- references
[11,21,31]
{"0":10,"2":30}
[0,1,2]
[10,20,30]
-- nested
int(20)
int(10)
int(1)
int(40)
int(1)
int(20)
[5,"c"]
Cannot rewind a LazyIterator that was already run
null => 1
[1] => 2
