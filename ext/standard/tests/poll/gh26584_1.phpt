--TEST--
GH-26584: UAF in Io\Poll\Context::add() when stream_cast() removes the existing watcher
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

function test(bool $sameFd, bool $keepHandle): void {
    list($a, $b) = pt_new_socket_pair();
    $ctx = pt_new_stream_poll();

    W::$onCast = fn () => $a;
    $handle = new StreamPollHandle(fopen('ww://', 'r'));
    $old = $ctx->add($handle, [Io\Poll\Event::Write], 'old');
    if (!$keepHandle) {
        $handle = null;
    }

    // Called by the second add(), which looks up the fd of the watcher registered above
    W::$onCast = function () use (&$old, $a, $b, $sameFd) {
        $old->remove();
        $old = null;
        return $sameFd ? $a : $b;
    };
    $new = $ctx->add(new StreamPollHandle($a), [Io\Poll\Event::Write], 'new');
    var_dump($old, $new->isActive());

    foreach ($ctx->wait(Time\Duration::fromSeconds(0)) as $watcher) {
        var_dump($watcher->getData());
    }
}

test(sameFd: false, keepHandle: true);
test(sameFd: false, keepHandle: false);
test(sameFd: true, keepHandle: false);
?>
--EXPECT--
NULL
bool(true)
string(3) "new"
NULL
bool(true)
string(3) "new"
NULL
bool(true)
string(3) "new"
