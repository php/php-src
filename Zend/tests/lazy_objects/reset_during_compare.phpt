--TEST--
Lazy objects: comparison of a proxy that is reset by __toString() during the walk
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

function proxy(bool $resetting): object
{
    $proxy = new ReflectionClass(Plain::class)->newLazyProxy(
        function ($proxy) use ($resetting) {
            return filled(Plain::class, $resetting ? new Resetter(fn() => reset_proxy($proxy)) : 'x');
        });
    new ReflectionClass(Plain::class)->initializeLazyObject($proxy);
    return $proxy;
}

$plain = filled(Plain::class, 'x');

var_dump(proxy(true) == $plain);
var_dump($plain == proxy(true));
var_dump(proxy(true) == proxy(false));
var_dump(proxy(false) == proxy(true));

?>
--EXPECT--
bool(true)
bool(true)
bool(true)
bool(true)
