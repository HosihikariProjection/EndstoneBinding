#nullable enable

namespace Hosihikari.Binding.Endstone.Interop.endstone;

public sealed unsafe partial class Player
{
    /// <summary>
    /// Sends a raw packet payload without UTF-8 text encoding. The shim passes the bytes to
    /// <c>endstone::Player::sendPacket(int, std::string_view)</c> unchanged, so the payload may
    /// contain arbitrary binary data such as an UpdateBlock packet.
    /// </summary>
    public void sendPacket(int packet_id, System.ReadOnlySpan<byte> payload)
    {
        byte empty = 0;
        fixed (byte* payloadPointer = payload)
        {
            var pointer = payload.Length == 0 ? &empty : payloadPointer;
            NativeMethods.TablePtr->C0.hs_method_16e86b9c(
                (void*)__hosihikari_shim_handle,
                packet_id,
                pointer,
                (nuint)payload.Length
            );
        }
    }
}
