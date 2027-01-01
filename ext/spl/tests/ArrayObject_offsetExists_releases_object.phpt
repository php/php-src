--TEST--
ArrayObject: isset()/empty() when an overridden offsetExists() releases the object
--FILE--
<?php
class ReleasingArrayObject extends ArrayObject {
    public function offsetExists(mixed $key): bool {
        $GLOBALS['a'] = null;
        return true;
    }
}

$a = new ReleasingArrayObject(['x' => 1]);
var_dump(empty($a['x']));
var_dump($a);

$a = new ReleasingArrayObject(['x' => 1]);
var_dump(isset($a['x']));
var_dump($a);
?>
--EXPECT--
bool(false)
NULL
bool(true)
NULL
