--TEST--
GH-26256: Io\Poll\Context::add() throws for a stream that cannot be polled without a warning
--FILE--
<?php
require_once __DIR__ . '/poll.inc';

$ctx = pt_new_stream_poll();

$stream = fopen('php://memory', 'r+');
try {
    $ctx->add(new StreamPollHandle($stream), [Io\Poll\Event::Read]);
    echo "added\n";
} catch (Io\Poll\InvalidHandleException $e) {
    echo $e->getMessage(), "\n";
}
?>
--EXPECT--
Invalid handle for polling
