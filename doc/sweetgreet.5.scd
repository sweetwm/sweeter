sweetgreet(5)

# NAME

sweetgreet - configuration file for the sweetgreet greeter

# DESCRIPTION

*sweetgreet*(1) reads _/etc/sweetgreet/config.toml_, or the file given with
*--config*. The file is TOML and optional; every key has a default. There is
no per-user configuration: the greeter runs before anyone logs in, as the
greeter user, which must be able to read the file.

The file is applied only when every key in it is valid. An unknown key, a
wrong type or a bad value ignores the whole file: the greeter still starts
with the defaults and the flags. *sweetgreet --check* reports the problem
without starting.

Every key can also be set with *--set* _KEY_=_VALUE_, which wins over the
file.

Colours are _"#rrggbb"_ or _"#rrggbbaa"_.

# BACKGROUND

*background.color*
	The background colour. Default _"#23262e"_.

# EXAMPLE

```
[background]
color = "#1a1b26"
```

# SEE ALSO

*sweetgreet*(1)
