# Security

Please report vulnerabilities through GitHub's private reporting, in the **Security** tab of this repository, **Report a
vulnerability**, and not in a public issue. English or Portuguese.

Only the latest release gets fixes. This is a one-person project: expect a first answer within about two weeks.

What is most useful to look at: the parsers of what arrives from the goggles or from a file (`windows/dvr_recording.h`,
`windows/liveview.h`, `windows/screencast.h`, `windows/tinkerglass.h` and the `liveview/` and `cable/` folders on Android), the
change to the USB network adapter with administrator rights (`windows/usb_network.h`), and the Android accessibility service and
VPN.
