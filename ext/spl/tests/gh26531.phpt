--TEST--
GH-26531 (AppendIterator crashes on a non-iterator added through getArrayIterator())
--FILE--
<?php

foreach ([new stdClass, 42, null, 'str'] as $value) {
    $it = new AppendIterator();
    $it->getArrayIterator()->append($value);
    try {
        foreach ($it as $v) {
            var_dump($v);
        }
    } catch (TypeError $e) {
        echo $e->getMessage(), "\n";
    }
    var_dump($it->valid(), $it->getInnerIterator());
}

echo "-- after a valid iterator --\n";
$it = new AppendIterator();
$it->append(new ArrayIterator([1, 2]));
$it->getArrayIterator()->append(new stdClass);
try {
    foreach ($it as $v) {
        var_dump($v);
    }
} catch (TypeError $e) {
    echo $e->getMessage(), "\n";
}

echo "-- append() after a non-iterator --\n";
$it = new AppendIterator();
$it->getArrayIterator()->append(new stdClass);
$it->append(new ArrayIterator([3]));
var_dump($it->current());

echo "-- IteratorAggregate still works --\n";
$it = new AppendIterator();
$it->getArrayIterator()->append(new ArrayObject([4, 5]));
foreach ($it as $v) {
    var_dump($v);
}

?>
--EXPECT--
AppendIterator::getArrayIterator() must only contain iterators, stdClass given
bool(false)
NULL
AppendIterator::getArrayIterator() must only contain iterators, int given
bool(false)
NULL
AppendIterator::getArrayIterator() must only contain iterators, null given
bool(false)
NULL
AppendIterator::getArrayIterator() must only contain iterators, string given
bool(false)
NULL
-- after a valid iterator --
int(1)
int(2)
AppendIterator::getArrayIterator() must only contain iterators, stdClass given
-- append() after a non-iterator --
int(3)
-- IteratorAggregate still works --
int(4)
int(5)
