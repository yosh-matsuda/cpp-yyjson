import os

from conan import ConanFile
from conan.errors import ConanInvalidConfiguration
from conan.tools.build import check_min_cppstd
from conan.tools.cmake import CMake, CMakeToolchain, cmake_layout
from conan.tools.files import copy, get, rmdir
from conan.tools.microsoft import is_msvc

required_conan_version = ">=2.0.9"


class CppYyjsonConan(ConanFile):
    name = "cpp-yyjson"
    description = "C++20 JSON data binding, DOM access and JSON Schema export with a SIMD backend"
    license = "MIT", "Apache-2.0"
    url = "https://github.com/conan-io/conan-center-index"
    homepage = "https://github.com/yosh-matsuda/cpp-yyjson"
    topics = ("json", "serialization", "deserialization", "json-schema")
    package_type = "static-library"
    settings = "os", "arch", "compiler", "build_type"
    options = {
        "fPIC": [True, False],
        "with_avx2": [True, False],
        "with_codegen": [True, False],
    }
    default_options = {
        "fPIC": True,
        "with_avx2": False,
        "with_codegen": False,
    }

    def export_sources(self):
        copy(self, "cpp_yyjson_cli.cmake", self.recipe_folder, self.export_sources_folder)

    def config_options(self):
        if self.settings.os == "Windows":
            del self.options.fPIC

    def layout(self):
        cmake_layout(self, src_folder="src")

    def validate(self):
        check_min_cppstd(self, 20)
        if self.options.with_avx2 and self.settings.arch not in ("x86", "x86_64"):
            raise ConanInvalidConfiguration("with_avx2 requires an x86 or x86_64 target")

    def source(self):
        get(self, **self.conan_data["sources"][self.version], strip_root=True)

    def generate(self):
        tc = CMakeToolchain(self)
        tc.cache_variables["CPPYYJSON_BUILD_TEST"] = False
        tc.cache_variables["CPPYYJSON_USE_BUNDLED_YYJSON"] = True
        tc.cache_variables["CPPYYJSON_ENABLE_AVX2"] = bool(self.options.with_avx2)
        tc.cache_variables["CPPYYJSON_BUILD_CODEGEN"] = bool(self.options.with_codegen)
        tc.generate()

    def build(self):
        cmake = CMake(self)
        cmake.configure()
        cmake.build()

    def package(self):
        copy(self, "LICENSE*", src=self.source_folder, dst=os.path.join(self.package_folder, "licenses"),
             keep_path=False)
        CMake(self).install()
        modules = os.path.join(self.package_folder, "lib", "cmake")
        rmdir(self, modules)
        copy(self, "cpp_yyjson_codegen.cmake", os.path.join(self.source_folder, "cmake"), modules)
        if self.options.with_codegen:
            copy(self, "cpp_yyjson_cli.cmake", os.path.dirname(self.source_folder), modules)

    def package_info(self):
        self.cpp_info.set_property("cmake_file_name", "cpp_yyjson")
        self.cpp_info.set_property("cmake_target_name", "cpp_yyjson::cpp_yyjson")
        self.cpp_info.libs = ["cpp_yyjson"]
        modules = ["lib/cmake/cpp_yyjson_codegen.cmake"]
        if self.options.with_codegen:
            modules.append("lib/cmake/cpp_yyjson_cli.cmake")
        else:
            self.cpp_info.bindirs = []
        self.cpp_info.set_property("cmake_build_modules", modules)
        if is_msvc(self):
            self.cpp_info.cxxflags.append("/Zc:preprocessor")
