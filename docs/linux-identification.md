# Linux Port Identification

Linux `dmesg` normally prints the CDC ACM kernel interface numbers, not the USB
interface strings:

```text
cdc_acm 1-4.2:1.0: ttyACM0: USB ACM device
cdc_acm 1-4.2:1.2: ttyACM1: USB ACM device
cdc_acm 1-4.2:1.4: ttyACM2: USB ACM device
cdc_acm 1-4.2:1.6: ttyACM3: USB ACM device
```

For the default firmware, the mapping is:

```text
1.0 -> CDC0 -> CDC1
1.2 -> CDC1 -> CDC0
1.4 -> CDC2 -> CDC3
1.6 -> CDC3 -> CDC2
```

To print the discovered mapping:

```sh
python3 tools/test_com0com.py --list-only
```

To create stable Linux device links:

```sh
sudo cp udev/99-pico-com0com.rules /etc/udev/rules.d/
sudo udevadm control --reload-rules
sudo udevadm trigger
```

The default 4xCDC build then exposes:

```text
/dev/pico-com0com-cdc0-pair-cdc1
/dev/pico-com0com-cdc1-pair-cdc0
/dev/pico-com0com-cdc2-pair-cdc3
/dev/pico-com0com-cdc3-pair-cdc2
```
