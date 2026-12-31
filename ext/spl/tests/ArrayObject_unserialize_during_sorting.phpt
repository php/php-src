--TEST--
ArrayObject::__unserialize() is prohibited during sorting
--FILE--
<?php
$ao = new ArrayObject([3, 1, 2]);
foreach ([[16777216, null, [], null], [0, [], [], null]] as $data) {
    try {
        $ao->uasort(fn($a, $b) => $ao->__unserialize($data));
    } catch (Error $e) {
        echo $e->getMessage(), "\n";
    }
    var_dump(count($ao));
}
?>
--EXPECT--
Modification of ArrayObject during sorting is prohibited
int(3)
Modification of ArrayObject during sorting is prohibited
int(3)
