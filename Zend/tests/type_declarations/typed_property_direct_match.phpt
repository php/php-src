--TEST--
Typed property writes preserve assignment results and enforce additional reference types
--FILE--
<?php
class Item {}
class Child extends Item {}
class Box {
    public ?Item $item;
    public int|string $value;
    public int $number;
    public ?string $label;
}

foreach ([new Item, new Child, new stdClass] as $item) {
    $box = new Box;
    try {
        $box->item = $item;
        var_dump($box->item === $item);
    } catch (TypeError $e) {
        echo $e->getMessage(), "\n";
    }
}
var_dump($box->value = '42');
var_dump($box->number = '42');
var_dump($box->label = null);
var_dump($box->label = new class {
    public function __toString(): string {
        return 'label';
    }
});
$box->value =& $box->number;
try {
    $box->value = 'invalid';
} catch (TypeError $e) {
    echo $e->getMessage(), "\n";
}
var_dump($box->value, $box->number);
?>
--EXPECT--
bool(true)
bool(true)
Cannot assign stdClass to property Box::$item of type ?Item
string(2) "42"
int(42)
NULL
string(5) "label"
Cannot assign string to reference held by property Box::$number of type int
int(42)
int(42)
