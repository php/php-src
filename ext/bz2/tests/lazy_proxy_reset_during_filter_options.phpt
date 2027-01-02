--TEST--
bzip2.compress filter options from a lazy proxy that is reset by the error handler of a conversion warning
--EXTENSIONS--
bz2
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

class Options
{
    public $blocks;
    public $work;
}

$proxy = new ReflectionClass(Options::class)->newLazyProxy(
    function ($proxy) {
        set_error_handler(function ($errno, $message) use ($proxy) {
            if ($errno === E_WARNING) {
                reset_proxy($proxy);
            }
            return true;
        });
        $options = new Options;
        $options->blocks = '5x';
        $options->work = 30;
        return $options;
    });
$walked = $proxy;
$stream = fopen('php://memory', 'w+');
var_dump(is_resource(stream_filter_append($stream, 'bzip2.compress', STREAM_FILTER_WRITE, $proxy)));
var_dump(new ReflectionClass(Options::class)->isUninitializedLazyObject($walked));

?>
--EXPECTF--
Deprecated: stream_filter_append(): Passing an object for filter parameters for bzip2.compress is deprecated, call get_object_vars() first instead in %s on line %d
bool(true)
bool(true)
