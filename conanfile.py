from conan import ConanFile

class MDGateway(ConanFile):
    settings = "os", "compiler", "build_type", "arch"
    generators = "CMakeDeps", "CMakeToolchain"
    requires = (
        "boost/1.85.0",
        "gtest/1.14.0",
        "hdrhistogram-c/0.11.0",
        "cxxopts/3.1.1",
        "nlohmann_json/3.11.3"
    )
    default_options = {"boost/*:header_only": True}

