--TEST--
md5_file() returns false when a read fails
--FILE--
<?php
class ErrorStream
{
    public $context;
    private int $position = 0;

    public function stream_open(string $path): bool
    {
        return true;
    }

    public function stream_read(int $count): string|false
    {
        return $this->position++ === 0 ? 'prefix' : false;
    }

    public function stream_eof(): bool
    {
        return false;
    }
}

stream_wrapper_register('error', ErrorStream::class);

var_dump(@md5_file(__DIR__));
var_dump(@md5_file('error://file'));
var_dump(@hash_file('md5', __DIR__));
?>
--EXPECT--
bool(false)
bool(false)
bool(false)
