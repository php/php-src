--TEST--
GH-26584: Io\Poll\Context::add() when stream_cast() closes the added stream or raises an error
--FILE--
<?php
require_once __DIR__ . '/poll.inc';

class W {
    public $context;
    public static Closure $onCast;

    function stream_open($path, $mode, $options, &$opened_path) {
        return true;
    }

    function stream_cast($as) {
        return (self::$onCast)();
    }
}

stream_wrapper_register('ww', 'W');

echo "stream_cast() closes the added stream\n";
list($a, $b) = pt_new_socket_pair();
$ctx = pt_new_stream_poll();
W::$onCast = fn () => $a;
$old = $ctx->add(new StreamPollHandle(fopen('ww://', 'r')), [Io\Poll\Event::Write], 'old');
W::$onCast = function () use ($a, $b) {
    fclose($a);
    return $b;
};
try {
    $ctx->add(new StreamPollHandle($a), [Io\Poll\Event::Write], 'new');
} catch (Io\Poll\InvalidHandleException $e) {
    echo $e::class, ': ', $e->getMessage(), "\n";
}
var_dump($old->isActive(), count($ctx->wait(Time\Duration::fromSeconds(0))));

echo "stream_cast() error is thrown\n";
list($a, $b) = pt_new_socket_pair();
fwrite($b, 'hello');
fread($a, 1);
$ctx = pt_new_stream_poll();
W::$onCast = fn () => $a;
set_error_handler(fn ($no, $str) => throw new ErrorException($str));
try {
    $ctx->add(new StreamPollHandle(fopen('ww://', 'r')), [Io\Poll\Event::Write], 'wrapped');
} catch (ErrorException $e) {
    echo $e::class, ': ', $e->getMessage(), "\n";
}
restore_error_handler();
var_dump(count($ctx->wait(Time\Duration::fromSeconds(0))));
$direct = $ctx->add(new StreamPollHandle($a), [Io\Poll\Event::Write], 'direct');
var_dump($direct->isActive());
?>
--EXPECT--
stream_cast() closes the added stream
Io\Poll\InvalidHandleException: Invalid handle for polling
bool(false)
int(0)
stream_cast() error is thrown
ErrorException: Io\Poll\Context::add(): 4 bytes of buffered data lost during stream conversion!
int(0)
bool(true)
