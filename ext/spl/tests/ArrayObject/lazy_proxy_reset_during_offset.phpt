--TEST--
ArrayObject offset access on a lazy proxy that is reset by the error handler of the offset deprecation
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

function proxy(): object
{
    $proxy = new ReflectionClass(Plain::class)->newLazyProxy(
        function ($proxy) {
            set_error_handler(function ($errno, $message) use ($proxy) {
                echo $message, "\n";
                reset_proxy($proxy);
                return true;
            });
            $object = new Plain;
            $object->first = 'fff';
            $object->second = 'sss';
            $object->third = 'ttt';
            return $object;
        });
    new ReflectionClass(Plain::class)->initializeLazyObject($proxy);
    return $proxy;
}

$array = new ArrayObject(proxy());
var_dump($array[1.5] ?? 'none');
restore_error_handler();

$array = new ArrayObject(proxy());
var_dump(isset($array[null]));
restore_error_handler();

?>
--EXPECT--
ArrayObject::__construct(): Using an object as a backing array for ArrayObject is deprecated, as it allows violating class constraints and invariants
Implicit conversion from float 1.5 to int loses precision
string(4) "none"
ArrayObject::__construct(): Using an object as a backing array for ArrayObject is deprecated, as it allows violating class constraints and invariants
Using null as an array offset is deprecated, use an empty string instead
bool(false)
