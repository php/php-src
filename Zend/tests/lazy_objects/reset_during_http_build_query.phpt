--TEST--
Lazy objects: http_build_query() of a proxy that is reset by a nested initializer during the walk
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

$proxy = new ReflectionClass(Plain::class)->newLazyProxy(
    function ($proxy) {
        $ghost = new ReflectionClass(Plain::class)->newLazyGhost(
            function ($ghost) use ($proxy) {
                reset_proxy($proxy);
                $ghost->first = 1;
                $ghost->second = 2;
                $ghost->third = 3;
            });
        return filled(Plain::class, $ghost);
    });
echo http_build_query($proxy), "\n";

?>
--EXPECTF--
Deprecated: http_build_query(): Passing an object for argument #1 $data to http_build_query() is deprecated, call get_object_vars() first instead in %s on line %d

Deprecated: http_build_query(): object values within argument #1 $data to http_build_query() being interpreted as arrays is deprecated, instead the $data argument should be preprocessed with get_object_vars() in %s on line %d
first%5Bfirst%5D=1&first%5Bsecond%5D=2&first%5Bthird%5D=3&second=sss&third%5B0%5D=ttt
