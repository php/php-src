--TEST--
Lazy objects: get_object_vars() of a proxy that is reset by a property hook during the walk
--FILE--
<?php

class Plain
{
    public $first;
    public $second;
    public $third;
}

function reset_proxy(object $object)
{
    global $fill;

    $class = $object::class;
    if (new ReflectionClass($class)->isUninitializedLazyObject($object)) {
        return;
    }
    new ReflectionClass($class)->resetAsLazyProxy($object, fn() => new $class);

    // Reuse the memory of the released instance
    for ($i = 0; $i < 100; $i++) {
        $fill[] = new $class;
    }
}

function filled(string $class, $first): object
{
    $object = new $class;
    $object->first = $first;
    $object->second = 'sss';
    $object->third = ['ttt'];
    return $object;
}

class Hooked
{
    public $trigger { get { reset_proxy($GLOBALS['proxy']); return 1; } }
    public $second;
    public $third;
}

$proxy = new ReflectionClass(Hooked::class)->newLazyProxy(
    function ($proxy) {
        $object = new Hooked;
        $object->second = 'sss';
        $object->third = ['ttt'];
        return $object;
    });
var_dump(get_object_vars($proxy));

?>
--EXPECT--
array(3) {
  ["trigger"]=>
  int(1)
  ["second"]=>
  string(3) "sss"
  ["third"]=>
  array(1) {
    [0]=>
    string(3) "ttt"
  }
}
