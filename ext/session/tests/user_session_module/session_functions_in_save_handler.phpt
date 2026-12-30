--TEST--
Session functions called from a save handler leave the running session alone
--EXTENSIONS--
session
--INI--
session.gc_probability=0
session.use_cookies=0
session.use_strict_mode=0
session.cache_limiter=
--FILE--
<?php

class Handler implements SessionHandlerInterface, SessionIdInterface, SessionUpdateTimestampHandlerInterface
{
    public array $calls = [];

    public function open(string $path, string $name): bool
    {
        $this->calls[] = 'open';
        return true;
    }

    public function close(): bool
    {
        $this->calls[] = 'close';
        var_dump(session_destroy(), session_start());
        return true;
    }

    public function read(string $id): string|false
    {
        $this->calls[] = "read $id";
        return '';
    }

    public function write(string $id, string $data): bool
    {
        $this->calls[] = "write $id $data";
        var_dump(
            session_write_close(),
            session_abort(),
            session_reset(),
            session_regenerate_id(),
            session_gc(),
        );
        return true;
    }

    public function destroy(string $id): bool
    {
        $this->calls[] = 'destroy';
        return true;
    }

    public function gc(int $max_lifetime): int|false
    {
        $this->calls[] = 'gc';
        return 0;
    }

    public function create_sid(): string
    {
        $this->calls[] = 'create_sid';
        return 'second';
    }

    public function validateId(string $id): bool
    {
        return true;
    }

    public function updateTimestamp(string $id, string $data): bool
    {
        return true;
    }
}

$handler = new Handler();
session_set_save_handler($handler);
session_id('first');
session_start();
$_SESSION['x'] = 1;
var_dump(session_write_close());
var_dump(session_status() === PHP_SESSION_NONE);
print_r($handler->calls);

?>
--EXPECTF--
Warning: session_write_close(): Cannot call session save handler in a recursive manner in %s on line %d

Warning: session_abort(): Cannot call session save handler in a recursive manner in %s on line %d

Warning: session_reset(): Cannot call session save handler in a recursive manner in %s on line %d

Warning: session_regenerate_id(): Cannot call session save handler in a recursive manner in %s on line %d

Warning: session_gc(): Cannot call session save handler in a recursive manner in %s on line %d
bool(false)
bool(false)
bool(false)
bool(false)
bool(false)

Warning: session_destroy(): Cannot call session save handler in a recursive manner in %s on line %d

Notice: session_start(): Ignoring session_start() because a session is already active (started from %s on line %d) in %s on line %d
bool(false)
bool(true)
bool(true)
bool(true)
Array
(
    [0] => open
    [1] => read first
    [2] => write first x|i:1;
    [3] => close
)
