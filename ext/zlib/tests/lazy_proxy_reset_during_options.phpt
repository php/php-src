--TEST--
zlib option readers on a lazy proxy that is reset by the error handler of a conversion warning
--EXTENSIONS--
zlib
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
    public $level;
    public $memory;
    public $window;
}

function options(string $numeric)
{
    return new ReflectionClass(Options::class)->newLazyProxy(
        function ($proxy) use ($numeric) {
            set_error_handler(function ($errno, $message) use ($proxy) {
                if ($errno === E_WARNING) {
                    reset_proxy($proxy);
                }
                return true;
            });
            $options = new Options;
            $options->level = $numeric === 'level' ? '5x' : 5;
            $options->memory = $numeric === 'memory' ? '8x' : 8;
            $options->window = $numeric === 'window' ? '15x' : 15;
            return $options;
        });
}

var_dump(deflate_init(ZLIB_ENCODING_RAW, options('level')) instanceof DeflateContext);
var_dump(inflate_init(ZLIB_ENCODING_RAW, options('window')) instanceof InflateContext);
$stream = fopen('php://memory', 'w+');
var_dump(is_resource(stream_filter_append($stream, 'zlib.deflate', STREAM_FILTER_WRITE, options('memory'))));
var_dump(is_resource(stream_filter_append($stream, 'zlib.inflate', STREAM_FILTER_READ, options('window'))));

?>
--EXPECTF--
Deprecated: deflate_init(): Passing an object for argument #2 $option to deflate_init() is deprecated, call get_object_vars() first instead in %s on line %d
bool(true)
bool(true)
bool(true)
bool(true)
