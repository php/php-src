--TEST--
GH-26584: Io\Poll\Context::add() when stream_cast() of the existing watcher throws or adds another watcher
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

list($a, $b) = pt_new_socket_pair();

echo "stream_cast() throws\n";
$ctx = pt_new_stream_poll();
W::$onCast = fn () => $a;
$old = $ctx->add(new StreamPollHandle(fopen('ww://', 'r')), [Io\Poll\Event::Write], 'old');
W::$onCast = fn () => throw new Exception('cast failed');
try {
    @$ctx->add(new StreamPollHandle($a), [Io\Poll\Event::Write], 'new');
} catch (Exception $e) {
    echo $e::class, ': ', $e->getMessage(), "\n";
}
var_dump($old->isActive());

echo "stream_cast() adds another watcher that is stale\n";
$ctx = pt_new_stream_poll();
W::$onCast = fn () => $a;
$old = $ctx->add(new StreamPollHandle(fopen('ww://', 'r')), [Io\Poll\Event::Write], 'old');
$inner = null;
W::$onCast = function () use ($ctx, $old, $a, $b, &$inner) {
    W::$onCast = fn () => $a;
    $old->remove();
    $inner = $ctx->add(new StreamPollHandle(fopen('ww://', 'r')), [Io\Poll\Event::Write], 'inner');
    W::$onCast = fn () => $b;
    return $b;
};
$new = $ctx->add(new StreamPollHandle($a), [Io\Poll\Event::Write], 'new');
var_dump($old->isActive(), $inner->isActive(), $new->isActive());
foreach ($ctx->wait(Time\Duration::fromSeconds(0)) as $watcher) {
    var_dump($watcher->getData());
}
?>
--EXPECT--
stream_cast() throws
Exception: cast failed
bool(true)
stream_cast() adds another watcher that is stale
bool(false)
bool(false)
bool(true)
string(3) "new"
