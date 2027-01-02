--TEST--
Lazy objects: ArrayObject sorting of a proxy that is reset by the comparison during the sort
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

class Resetter implements Stringable
{
    public function __construct(private Closure $reset) {}

    public function __toString(): string
    {
        ($this->reset)();
        return 'x';
    }
}

$proxy = new ReflectionClass(Plain::class)->newLazyProxy(fn() => filled(Plain::class, 'fff'));
new ReflectionClass(Plain::class)->initializeLazyObject($proxy);
$array = new ArrayObject($proxy);
$array->uasort(function ($a, $b) use ($proxy) {
    reset_proxy($proxy);
    return 0;
});
var_dump(count($array));

$proxy = new ReflectionClass(Plain::class)->newLazyProxy(
    function ($proxy) {
        $object = filled(Plain::class, new Resetter(fn() => reset_proxy($proxy)));
        $object->third = 'ttt';
        return $object;
    });
new ReflectionClass(Plain::class)->initializeLazyObject($proxy);
$array = new ArrayObject($proxy);
$array->asort(SORT_STRING);
var_dump(count($array));

?>
--EXPECTF--
Deprecated: ArrayObject::__construct(): Using an object as a backing array for ArrayObject is deprecated, as it allows violating class constraints and invariants in %s on line %d
int(3)

Deprecated: ArrayObject::__construct(): Using an object as a backing array for ArrayObject is deprecated, as it allows violating class constraints and invariants in %s on line %d
int(3)
