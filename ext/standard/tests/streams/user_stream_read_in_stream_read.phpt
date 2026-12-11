--TEST--
User stream wrapper cannot read from its own stream in stream_read()
--FILE--
<?php
class ReadingWrapper {
    public $context;
    private bool $nested = false;

    public function stream_open($path, $mode, $options, &$opened_path) {
        return true;
    }

    public function stream_read($count) {
        if (!$this->nested) {
            $this->nested = true;
            var_dump(fread($GLOBALS['fp'], 8192));
        }
        return 'data';
    }

    public function stream_eof() {
        return true;
    }
}

stream_wrapper_register('reading', ReadingWrapper::class);
$fp = fopen('reading://', 'r');
var_dump(fread($fp, 8192));
?>
--EXPECTF--
Warning: fread(): Cannot read from the stream while it is being read in %s on line %d
bool(false)
string(4) "data"
