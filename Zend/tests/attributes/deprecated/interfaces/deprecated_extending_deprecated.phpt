--TEST--
#[\Deprecated]: Deprecated interfaces extending other deprecated interfaces don't have warnings
--FILE--
<?php

#[\Deprecated("please do not use")]
interface UpstreamInterface {}

#[\Deprecated("please do not use, since upstream is deprecated")]
interface DownstreamInterface extends UpstreamInterface {}

class Demo implements DownstreamInterface {}

?>
--EXPECTF--
Deprecated: Interface DownstreamInterface implemented by Demo is deprecated, please do not use, since upstream is deprecated in %s on line %d
