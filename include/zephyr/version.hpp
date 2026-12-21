// SPDX-License-Identifier: Apache-2.0
#pragma once
#include <cstdint>
#include <string_view>
#if __has_include("zephyr/app_version.h")
#include <zephyr/app_version.h>
#endif
#if __has_include("zephyr/version.h")
#include <zephyr/version.h>
#endif

namespace zephyr
{
/// @brief  A version number in the format of the kernel's and the application's
///         @c VERSION file: major.minor.patch, plus the tweak level.
struct version_number
{
    std::uint8_t major;
    std::uint8_t minor;
    std::uint8_t patch;
    std::uint8_t tweak;

    /// @brief  Determines if the version is unset.
    /// @return true if every part of the version is 0
    [[nodiscard]] constexpr bool empty() const { return to_uint32() == 0; }

    /// @brief  Tells the most significant part in which the two versions differ.
    /// @param  other: the version to compare with
    /// @return 4 if the major numbers differ, 3 if the minor ones, 2 if the patch levels,
    ///         1 if the tweak levels, 0 if the versions are equal
    [[nodiscard]] constexpr unsigned diff_depth(const version_number& other) const
    {
        if (major != other.major)
        {
            return 4;
        }
        if (minor != other.minor)
        {
            return 3;
        }
        if (patch != other.patch)
        {
            return 2;
        }
        if (tweak != other.tweak)
        {
            return 1;
        }
        return 0;
    }

    /// @brief  Encodes the version the same way as the @c KERNELVERSION and
    ///         @c APPVERSION macros.
    /// @return The version as 0xMMmmpptt
    [[nodiscard]] constexpr std::uint32_t to_uint32() const
    {
        return (static_cast<std::uint32_t>(major) << 24) |
               (static_cast<std::uint32_t>(minor) << 16) |
               (static_cast<std::uint32_t>(patch) << 8) | (static_cast<std::uint32_t>(tweak));
    }

    /// @brief  Decodes the version from the format of the @c KERNELVERSION and
    ///         @c APPVERSION macros.
    /// @param  v: the version as 0xMMmmpptt
    /// @return The decoded version
    [[nodiscard]] static constexpr version_number from_uint32(std::uint32_t v)
    {
        return version_number{
            .major = static_cast<std::uint8_t>((v >> 24) & 0xFF),
            .minor = static_cast<std::uint8_t>((v >> 16) & 0xFF),
            .patch = static_cast<std::uint8_t>((v >> 8) & 0xFF),
            .tweak = static_cast<std::uint8_t>(v & 0xFF),
        };
    }
};

#ifdef APPVERSION
/// @brief  The application's version, from its @c VERSION file.
[[nodiscard]] constexpr version_number app_version()
{
    return version_number::from_uint32(APPVERSION);
}

/// @brief  The application's version string, with the extra version and the tweak level.
[[nodiscard]] constexpr std::string_view app_version_string()
{
    return APP_VERSION_EXTENDED_STRING;
}
#endif

#ifdef KERNELVERSION
/// @brief  The kernel's version.
[[nodiscard]] constexpr version_number kernel_version()
{
    return version_number::from_uint32(KERNELVERSION);
}

/// @brief  The kernel's version string, with the extra version and the tweak level.
[[nodiscard]] constexpr std::string_view kernel_version_string()
{
    return KERNEL_VERSION_EXTENDED_STRING;
}
#endif

} // namespace zephyr
